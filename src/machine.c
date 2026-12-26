/*
 * machine.c - the PC around the CPU: PIC, PIT, keyboard controller, speaker
 * gate, and getting interrupts into lifted code.
 *
 * Lifted code runs to completion inside C calls, so nothing can interrupt it
 * the way an IRQ interrupts a real CPU. Instead every loop back-edge counts
 * down a budget (RECOMP_TICK in cpu.h) and recomp_tick() runs here: it moves
 * emulated time on, delivers the timer interrupts (the PIT's and the CMOS clock's) that fell due in order --
 * rendering audio up to each one, so what the music driver writes from its
 * interrupt lands where it was written -- then the keyboard's, the Sound Blaster's and the mouse's, and gives the
 * host a frame.
 *
 * See docs/STATUS.md, "Time".
 */
#include "machine.h"
#ifdef RECOMP_TRACE
void recomp_trace_dump(const char *why);
#endif
#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#define _mkdir(d) mkdir(d, 0777)
#endif
#ifdef _WIN32
#include <windows.h>
#ifdef OT_DEBUG
#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")
#endif
#else
#include <time.h>
#endif

CPU g_cpu;
int g_recomp_tick_budget = 1;

/* ---- host clock ------------------------------------------------------------ */

uint64_t host_us(void)
{
#ifdef _WIN32
    static LARGE_INTEGER f;
    LARGE_INTEGER c;
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (uint64_t)(c.QuadPart / f.QuadPart * 1000000 + (c.QuadPart % f.QuadPart) * 1000000 / f.QuadPart);
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000 + (uint64_t)t.tv_nsec / 1000;
#endif
}

static uint64_t t_start;
static uint64_t clk;                  /* PIT ticks: the guest's time */

uint64_t pit_now(void) { return clk; }

/* ---- PIC ----------------------------------------------------------------- */

static uint8_t pic_mask[2] = { 0xB8, 0xFF };   /* timer, keyboard, cascade, IRQ 7: unmasked by the sound driver */
static int in_irq;                     /* one interrupt at a time; no nesting */

/* ---- PIT ----------------------------------------------------------------- */

static uint32_t pit_div[3] = { 65536, 65536, 65536 };
static uint8_t  pit_mode_access[3] = { 3, 3, 3 };
static int      pit_flip[3];
static uint16_t pit_latch[3];
static int      pit_latched[3];
#define NEVER UINT64_MAX
static uint64_t next_t0;
static int      t0_pending, t0_once;  /* mode 0: one interrupt, then none until it is written again */

static uint64_t pit_start[3];

static uint16_t pit_count(int ch)
{
    uint64_t period = pit_div[ch];
    if (ch == 0 && t0_once) return (uint16_t)(period - (clk - pit_start[ch]));   /* mode 0 counts on past zero */
    return (uint16_t)(period - ((clk - pit_start[ch]) % period));
}

/* ---- the CMOS clock's periodic interrupt ------------------------------------
 * IRQ 8, 1024 times a second as the BIOS leaves it. MIDPAK plays the music from it
 * and leaves the timer to the program. Of the other registers only what it asks for. */

static uint8_t  cmos_i, cmos_a = 0x26, cmos_b = 0x02, cmos_c;
static uint64_t next_rtc = NEVER, rtc_start, rtc_n;
static int      rtc_pending;

static uint64_t rtc_due(uint64_t n)
{
    int rate = cmos_a & 15;
    if (rate < 3) rate += 7;                  /* 1 and 2 are 256 and 128 a second */
    return rtc_start + n * PIT_HZ / (32768u >> (rate - 1));
}

static void rtc_set(void)
{
    if (!(cmos_b & 0x40) || !(cmos_a & 15)) { next_rtc = NEVER; rtc_pending = 0; return; }
    rtc_start = clk; rtc_n = 1; next_rtc = rtc_due(1);
}

/* ---- keyboard controller ---------------------------------------------------- */

static uint8_t kq[64];
static int kq_head, kq_tail;
static uint8_t port60, port61 = 0x00;

void kbd_scancode(uint8_t sc)
{
    int n = (kq_tail + 1) & 63;
    if (n != kq_head) { kq[kq_tail] = sc; kq_tail = n; }
}

/* ---- ports ------------------------------------------------------------- */

int machine_port_in(uint16_t port, uint8_t *v)
{
    switch (port) {
    case 0x20: case 0xA0: *v = 0; return 1;
    case 0x21: *v = pic_mask[0]; return 1;
    case 0xA1: *v = pic_mask[1]; return 1;
    case 0x40: case 0x41: case 0x42: {
        int ch = port - 0x40;
        uint16_t c = pit_latched[ch] ? pit_latch[ch] : pit_count(ch);
        int acc = pit_mode_access[ch];
        if (acc == 1) *v = (uint8_t)c;
        else if (acc == 2) *v = (uint8_t)(c >> 8);
        else { *v = pit_flip[ch] ? (uint8_t)(c >> 8) : (uint8_t)c; pit_flip[ch] ^= 1;
               if (!pit_flip[ch]) pit_latched[ch] = 0; }
        return 1;
    }
    case 0x71:
        *v = cmos_i == 0x0A ? cmos_a : cmos_i == 0x0B ? cmos_b : cmos_i == 0x0C ? cmos_c : cmos_i == 0x0D ? 0x80 : 0;
        if (cmos_i == 0x0C) cmos_c = 0;        /* reading it lets the next interrupt come */
        return 1;
    case 0x60: *v = port60; return 1;
    case 0x61: {
        static uint8_t refresh;
        refresh ^= 0x10;
        *v = (uint8_t)((port61 & 0x0F) | refresh);
        return 1;
    }
    case 0x64: *v = (uint8_t)(0x14 | (kq_head != kq_tail ? 1 : 0)); return 1;
    }
    return 0;
}

int machine_port_out(uint16_t port, uint8_t v)
{
    switch (port) {
    case 0x20: case 0xA0: return 1;            /* EOI: nothing is held in service */
    case 0x21: pic_mask[0] = v; return 1;
    case 0xA1: pic_mask[1] = v; return 1;
    case 0x70: cmos_i = v & 0x7F; return 1;
    case 0x71:
        if (cmos_i == 0x0A) { cmos_a = v & 0x7F; rtc_set(); }
        if (cmos_i == 0x0B) { int on = (v ^ cmos_b) & 0x40; cmos_b = v; if (on) rtc_set(); }
        return 1;
    case 0x43: {
        int ch = v >> 6;
        if (ch == 3) return 1;                 /* read-back: not used */
        if (((v >> 4) & 3) == 0) { pit_latch[ch] = pit_count(ch); pit_latched[ch] = 1; pit_flip[ch] = 0; return 1; }
        pit_mode_access[ch] = (v >> 4) & 3;
        if (ch == 0) t0_once = ((v >> 1) & 7) == 0;
        pit_flip[ch] = 0;
        return 1;
    }
    case 0x40: case 0x41: case 0x42: {
        int ch = port - 0x40;
        static uint16_t acc[3];
        int a = pit_mode_access[ch];
        if (a == 1) acc[ch] = (acc[ch] & 0xFF00) | v;
        else if (a == 2) acc[ch] = (uint16_t)((acc[ch] & 0xFF) | v << 8);
        else if (!pit_flip[ch]) { acc[ch] = (acc[ch] & 0xFF00) | v; pit_flip[ch] = 1; return 1; }
        else { acc[ch] = (uint16_t)((acc[ch] & 0xFF) | v << 8); pit_flip[ch] = 0; }
        pit_div[ch] = acc[ch] ? acc[ch] : 65536;
        pit_start[ch] = clk;
        if (ch == 0) { next_t0 = clk + pit_div[0]; }
        if (ch == 2) audio_speaker((port61 & 3) == 3, (uint16_t)pit_div[2]);
        return 1;
    }
    case 0x60: case 0x64: return 1;            /* LEDs, controller commands */
    case 0x61:
        port61 = v;
        audio_speaker((v & 3) == 3, (uint16_t)pit_div[2]);
        return 1;
    }
    return 0;
}

static int warned_ports[0x400];

uint8_t port_in8(CPU *cpu, uint16_t port)
{
    uint8_t v = 0xFF;
    (void)cpu;
    clk++;                                     /* an ISA read takes about a microsecond, on any CPU */
    if (clk >= next_t0 || clk >= next_rtc) g_recomp_tick_budget = 0;        /* a timer is due: poll at the next back-edge */
    if (vga_port_in(port, &v) || audio_port_in(port, &v) || machine_port_in(port, &v)) return v;
    if (port < 0x400 && !warned_ports[port]++) trace("[port] in %03X\n", port);
    return 0xFF;
}

void port_out8(CPU *cpu, uint16_t port, uint8_t v)
{
    (void)cpu;
    if (vga_port_out(port, v) || audio_port_out(port, v) || machine_port_out(port, v)) return;
    if (port < 0x400 && !warned_ports[port]++) trace("[port] out %03X = %02X\n", port, v);
}

uint16_t port_in16(CPU *cpu, uint16_t port)
{
    return (uint16_t)(port_in8(cpu, port) | port_in8(cpu, (uint16_t)(port + 1)) << 8);
}

void port_out16(CPU *cpu, uint16_t port, uint16_t v)
{
    port_out8(cpu, port, (uint8_t)v);
    port_out8(cpu, (uint16_t)(port + 1), (uint8_t)(v >> 8));
}

/* ---- dispatch ----------------------------------------------------------- */

/* codeblob_lookup (recomp16/codeblob.h), over the running program's tables. */
static int64_t blob_lookup(uint16_t seg, uint16_t off)
{
    const Program *g = g_prog;
    for (unsigned s = 0; s < g->blob_slots; s++)
        if (g->blob_seg[s] == seg) return (int64_t)g->blob_virt[s] + off;
    const uint8_t *p = &g_cpu.mem[(((uint32_t)seg << 4) + off) & 0xFFFFF];
    for (unsigned i = 0; i < g->nblobs; i++)
        if (g->blobs[i].off == off && !memcmp(p, g->blobs[i].sig, CODEBLOB_SIG)) {
            g->blob_seg[g->blobs[i].slot] = seg;
            trace("[blob] driver %u at %04X\n", g->blobs[i].slot, seg);
            return (int64_t)g->blobs[i].virt + off;
        }
    return -1;
}

static void (*lookup(uint16_t seg, uint16_t off))(CPU *)
{
    int32_t lin = ((int32_t)seg - LOAD_SEG) * 16 + off;
    unsigned lo = 0, hi = g_prog->nfuncs;
    while (lo < hi) {
        unsigned mid = (lo + hi) / 2;
        if ((int32_t)g_prog->funcs[mid].addr < lin) lo = mid + 1; else hi = mid;
    }
    if (lo < g_prog->nfuncs && (int32_t)g_prog->funcs[lo].addr == lin) return g_prog->funcs[lo].fn;
    /* a driver the program loaded from its archive */
    int64_t key = blob_lookup(seg, off);
    if (key < 0) return NULL;
    lo = 0, hi = g_prog->nfuncs;
    while (lo < hi) {
        unsigned mid = (lo + hi) / 2;
        if ((int64_t)g_prog->funcs[mid].addr < key) lo = mid + 1; else hi = mid;
    }
    return (lo < g_prog->nfuncs && (int64_t)g_prog->funcs[lo].addr == key) ? g_prog->funcs[lo].fn : NULL;
}

/* Code at seg:off the executable does not have: outside the load image, or
 * bytes there that differ from it (unpacked over the heap). */
static int runtime_code(uint16_t seg, uint16_t off)
{
    uint32_t phys = ((uint32_t)seg << 4) + off;
    if (phys >= 0xA0000 || seg < PSP_SEG) return 0;   /* not RAM, or a null far pointer */
    int32_t lin = ((int32_t)seg - LOAD_SEG) * 16 + off;
    if (lin < 0 || lin + 8 > (int32_t)g_prog->image_len) return 1;
    return memcmp(&g_cpu.mem[phys], &g_prog->image[lin], 8) != 0;
}

/* An address the guest jumped to that has no lifted function. Recorded so the
 * next `tools/lift.py` run makes it an entry point (load segment form; the
 * lifter converts it back). */
static void miss(const char *how, uint16_t seg, uint16_t off)
{
    static uint32_t seen[512]; static int nseen;
    uint32_t key = (uint32_t)seg << 16 | off;
    for (int i = 0; i < nseen; i++) if (seen[i] == key) return;
    if (nseen < 512) seen[nseen++] = key;
    int64_t virt = blob_lookup(seg, off);
    if (virt < 0 && runtime_code(seg, off)) {
        char d[256]; snprintf(d, sizeof d, "work/%s/blobs", g_prog->id);
        _mkdir(d);
        codeblob_capture(g_cpu.mem, seg, d);
    }
    fprintf(stderr, "[miss] %s %04X:%04X (image %05X)\n", how, seg, off,
            (unsigned)(((int32_t)seg - LOAD_SEG) * 16 + off));
#ifdef RECOMP_TRACE
    recomp_trace_dump("miss");
#endif
    { void host_backtrace(void); host_backtrace(); }
    char p[256]; snprintf(p, sizeof p, "work/%s/misses.txt", g_prog->id);
    FILE *f = fopen(p, "a");
    /* inside a driver: its virtual paragraph, which the lifter knows it by */
    if (f) { fprintf(f, "%04X:%04X\n", virt < 0 ? seg : (unsigned)((virt - off) >> 4), off); fclose(f); }
    if (g_opt.headless) fatal("nothing is lifted there");           /* what follows would be nonsense */
}

/* `jmp far [old]` / `pushf; call far [old]` into the BIOS: chain to the
 * built-in handler and return through its IRET. */
static void stub_iret(CPU *cpu, uint16_t off)
{
    bios_builtin(cpu, off);
    cpu->sp += 4;
    cpu->flags = pop16(cpu);
}

void recomp_dispatch(CPU *cpu, uint16_t seg, uint16_t off)
{
    if (seg == bios_stub_seg()) { stub_iret(cpu, off); return; }
    /* A routine that pops its own return address and jumps to it (Borland's
     * _setargv, which builds argv on the stack under itself) jumps to the
     * lifter's 0xFFFF sentinel: that is a return to the C caller, and the
     * guest has already taken the address off the stack. */
    if (off == 0xFFFF) return;
    void (*fn)(CPU *) = lookup(seg, off);
    if (fn) fn(cpu); else miss("jmp", seg, off);
}

void dispatch_near(CPU *cpu, uint16_t cs, uint16_t off)
{
    void (*fn)(CPU *) = lookup(cs, off);
    if (fn) fn(cpu); else { miss("call near", cs, off); cpu->sp += 2; }
}

void dispatch_far(CPU *cpu, uint16_t seg, uint16_t off)
{
    if (seg == bios_stub_seg() && off == 0x120) {     /* VESA's window routine (dos.c, vesa) */
        cpu->ax = 0x4F05; bios_int10(cpu); cpu->sp += 4; return;
    }
    if (seg == bios_stub_seg()) { stub_iret(cpu, off); return; }
    void (*fn)(CPU *) = lookup(seg, off);
    if (fn) { fn(cpu); return; }
    /* Borland's int86() with a variable vector writes `int nn / retf` into
     * data and far-calls it. Run that stub here instead of lifting it. */
    const uint8_t *p = &cpu->mem[((uint32_t)seg * 16 + off) & 0xFFFFF];
    if (p[0] == 0x55) p++;                      /* push bp / int nn / pop bp / retf */
    if (p[0] == 0xCD && (p[2] == 0xCB || (p[2] == 0x5D && p[3] == 0xCB))) {
        call_vector(cpu, p[1]); cpu->sp += 4; return;
    }
    /* Borland's intr() (REGPACK): mov bp,[bp+d8] / int nn / retf n */
    if (p[0] == 0x8B && p[1] == 0x6E && p[3] == 0xCD && p[5] == 0xCA) {
        cpu->bp = mem_read16(cpu, cpu->ss, (uint16_t)(cpu->bp + (int8_t)p[2]));
        call_vector(cpu, p[4]);
        cpu->sp = (uint16_t)(cpu->sp + 4 + (p[6] | p[7] << 8));
        return;
    }
    fprintf(stderr, "[miss] bytes");
    for (int i = 0; i < 16; i++) fprintf(stderr, " %02X", p[i]);
    fprintf(stderr, "\n");
    miss("call far", seg, off); cpu->sp += 4;
}

/* INT n: whatever the IVT holds, with the frame a real INT pushes. */
void call_vector(CPU *cpu, unsigned vec)
{
    uint8_t *v = &cpu->mem[vec * 4];
    uint16_t off = (uint16_t)(v[0] | v[1] << 8), seg = (uint16_t)(v[2] | v[3] << 8);
    if (seg == bios_stub_seg()) {
        if (!bios_builtin(cpu, off)) trace("[int] no handler for INT %02X\n", vec);
        return;
    }
    void (*fn)(CPU *) = lookup(seg, off);
    if (!fn) { fprintf(stderr, "[int] vector %02X unhooked\n", vec); miss("int", seg, off); return; }
    push16(cpu, cpu->flags);
    push16(cpu, seg);
    push16(cpu, 0xFFFF);
    cpu->flags &= ~(FLAG_IF | FLAG_TF);
    fn(cpu);                                   /* its IRET pops the frame */
}

void int_handler(CPU *cpu, unsigned num)
{
    if (num == 0x66 && cpu->ax != 0x689 && cpu->ax != 0x70C)
        trace("[66] AX=%04X BX=%04X CX=%04X DX=%04X\n", cpu->ax, cpu->bx, cpu->cx, cpu->dx);
    call_vector(cpu, num);
    if (num == 0x66 && cpu->ax && cpu->ax < 0x600) trace("[66]   -> %04X\n", cpu->ax);
}

static void irq(CPU *cpu, int line)
{
    in_irq = 1;
    call_vector(cpu, line < 8 ? 8 + line : 0x70 + line - 8);
    in_irq = 0;
}

static int irq_ok(CPU *cpu, int line)
{
    return !in_irq && (cpu->flags & FLAG_IF) && !(pic_mask[line >> 3] & (1 << (line & 7)));
}

/* Emulated time. Every interrupt poll (one per 2000 loop back-edges, or a DOS
 * or BIOS call that waits) moves it on to POLL ticks after the last one, and
 * every port read by one, so the guest runs at roughly the speed of a fast 486
 * and what it does never depends on the host. In a window it is then held to the wall clock: the guest
 * sleeps while it is ahead, and time is dropped if the host fell far behind. */
#define POLL 358                      /* 300 us */
static uint64_t polls, last_poll;
static int busy;

uint64_t emu_us(void) { return (uint64_t)(clk * (1e6 / PIT_HZ)); }

/* The game waits by reading its clock, millions of times a second here. On a 486 one
 * read with the arithmetic around it was some 20 us; charging that ends the waits at the
 * same moment and 20 times sooner for us. */
void guest_clock(void)
{
    clk += 24;
    if (clk >= last_poll + POLL || clk >= next_t0 || clk >= next_rtc) g_recomp_tick_budget = 0;
}

void machine_report(void)
{
    fprintf(stderr, "[time] %.1f s emulated, %.1f s real, %llu polls\n", emu_us() / 1e6, (host_us() - t_start) / 1e6, (unsigned long long)polls);
}

static void hold(void)
{
#ifdef _WIN32
    static HANDLE t;                  /* Sleep(1) is 15 ms for a process with no visible window (Windows 11) */
    LARGE_INTEGER due; due.QuadPart = -10000;            /* 1 ms */
    if (!t) t = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (t && SetWaitableTimer(t, &due, 0, NULL, NULL, FALSE)) WaitForSingleObject(t, 20);
    else Sleep(1);
#else
    struct timespec ms = { 0, 1000000 };
    nanosleep(&ms, NULL);
#endif
}

void recomp_tick(CPU *cpu)
{
    g_recomp_tick_budget = 2000;
    if (busy) return;
    busy = 1;
    polls++;

    uint64_t target = last_poll + POLL > clk ? last_poll + POLL : clk;      /* port reads since the last poll count towards it */
    if (!g_opt.headless || g_opt.realtime) {
        uint64_t real;
        while ((real = (uint64_t)((host_us() - t_start) * (PIT_HZ / 1e6))) + (uint64_t)(PIT_HZ / 1000) < target) hold();
        /* a little behind: no jump, the guest catches up by running, so that its own
         * measurement of the retrace at the start comes out the same as headless.
         * Far behind (the host was busy, a debugger): the time is lost, not replayed */
        if (real > target + (uint64_t)(PIT_HZ / 10)) t_start += (uint64_t)((real - target) * (1e6 / PIT_HZ));
    }
    for (;;) {
        uint64_t due = next_t0 < next_rtc ? next_t0 : next_rtc;
        int served = 0;
        if (due <= target) {
            if (due > clk) clk = due;
            if (due == next_t0) { next_t0 = t0_once ? NEVER : next_t0 + pit_div[0]; t0_pending = 1; }
            else { next_rtc = rtc_due(++rtc_n); if (!cmos_c) { cmos_c = 0xC0; rtc_pending = 1; } }
        }
        /* masked or cli: it waits, one pending at most */
        if (t0_pending && irq_ok(cpu, 0)) { t0_pending = 0; served = 1; audio_advance(clk); irq(cpu, 0); }
        if (rtc_pending && irq_ok(cpu, 8)) { rtc_pending = 0; served = 1; audio_advance(clk); irq(cpu, 8); }
        if (due > target && !served) break;
    }
    if (target > clk) clk = target;
    last_poll = clk;
    audio_advance(clk);

    while (kq_head != kq_tail && irq_ok(cpu, 1)) {
        port60 = kq[kq_head];
        kq_head = (kq_head + 1) & 63;
        irq(cpu, 1);
    }
    if (sb_irq_pending() && irq_ok(cpu, sb_irq_line())) { sb_irq_ack(); irq(cpu, sb_irq_line()); }
    if (!in_irq && (cpu->flags & FLAG_IF)) { in_irq = 1; mouse_deliver(cpu); in_irq = 0; }

    host_frame();
    busy = 0;
}

void irq_window(CPU *cpu) { if (t0_pending || rtc_pending || sb_irq_pending()) recomp_tick(cpu); }

void machine_init(void)
{
    t_start = host_us();
    next_t0 = pit_div[0];
}

void recomp_div0(const char *what)
{
    fprintf(stderr, "[cpu] divide fault (%s) at %04X:%04X\n", what, g_cpu.cs, g_cpu.ip);   /* DOS would end the program */
}

int cpu_lar(CPU *cpu, uint16_t sel, uint16_t *out) { (void)cpu; (void)sel; (void)out; return 0; }
int cpu_lsl(CPU *cpu, uint16_t sel, uint16_t *out) { (void)cpu; (void)sel; (void)out; return 0; }

int cpu_alloc_mem(CPU *cpu)
{
    cpu->mem = (uint8_t *)calloc(1, MEM_SIZE);
    return cpu->mem ? 0 : -1;
}

/* ---- debugging: OT_WATCH=<linear hex> reports every write to that byte
 * with the lifted functions most recently entered (build with
 * -DOT_TRACE=ON so the lifted code records them). */
#ifdef RECOMP_TRACE
static const char *ring[64];
static unsigned ring_n;
/* OT_CALLS=from-to (ms of game time): each lifted function entered in
 * that window, once, in order of first entry -- diff two runs to find the
 * code a key press reaches */
void host_backtrace(void);
void recomp_enter(const char *fn)
{
    if (!in_irq) ring[ring_n++ & 63] = fn;                 /* the program, not its interrupts */
    static int init;
    static unsigned from, to;
    static const char *seen[8192];
    static int nseen;
    static int count;                /* OT_COUNT=1: count entries instead, printed at exit */
    if (!init) { init = 1; const char *e = getenv("OT_CALLS"); if (!e || sscanf(e, "%u-%u", &from, &to) != 2) to = 0;
                 count = getenv("OT_COUNT") != NULL; }
    static const char *trap; static int trap_n;         /* OT_TRAP=<fn>: who called it */
    if (!trap) trap = getenv("OT_TRAP") ? getenv("OT_TRAP") : "";
    if (*trap && trap_n < 40 && !strcmp(trap, fn)) { trap_n++; host_backtrace(); }
    if (!to) return;
    uint64_t ms = emu_us() / 1000;
    if (ms < from || ms >= to) return;
    if (count) { void count_call(const char *); count_call(fn); return; }
    for (int i = 0; i < nseen; i++) if (seen[i] == fn) return;
    if (nseen < 8192) seen[nseen++] = fn;
    fprintf(stderr, "[call] %s\n", fn);
}
static const char *cnt_fn[4096];
static unsigned cnt_n[4096];
static void count_report(void)
{
    for (int i = 0; i < 4096; i++) if (cnt_fn[i]) fprintf(stderr, "[count] %u %s\n", cnt_n[i], cnt_fn[i]);
}
void count_call(const char *fn)
{
    static int reg;
    if (!reg) { reg = 1; atexit(count_report); }
    unsigned h = (unsigned)(((uintptr_t)fn >> 3) * 2654435761u) & 4095;
    while (cnt_fn[h] && cnt_fn[h] != fn) h = (h + 1) & 4095;
    cnt_fn[h] = fn; cnt_n[h]++;
}
void recomp_trace_dump(const char *why)
{
    fprintf(stderr, "  [%s] last functions:", why);
    for (unsigned i = ring_n > 40 ? ring_n - 40 : 0; i < ring_n; i++) fprintf(stderr, " %s", ring[i & 63]);
    fprintf(stderr, "\n");
}
#endif

/* The host stack, symbolised (debug builds carry a PDB): lifted functions
 * keep their fn_ names, so this is the guest call chain. */
void host_backtrace(void)
{
#if defined(OT_DEBUG) && defined(_WIN32)
    static int init;
    HANDLE p = GetCurrentProcess();
    if (!init) {
        static char dir[MAX_PATH]; init = 1;
        GetModuleFileNameA(NULL, dir, sizeof dir); *strrchr(dir, '\\') = 0;     /* the PDB sits by the exe */
        SymInitialize(p, dir, TRUE);
    }
    void *fr[40]; USHORT n = CaptureStackBackTrace(1, 40, fr, NULL);
    char buf[sizeof(SYMBOL_INFO) + 128]; SYMBOL_INFO *si = (SYMBOL_INFO *)buf;
    si->SizeOfStruct = sizeof(SYMBOL_INFO); si->MaxNameLen = 127;
    fprintf(stderr, "   ");
    for (USHORT i = 0; i < n; i++)
        if (SymFromAddr(p, (DWORD64)(size_t)fr[i], NULL, si)) fprintf(stderr, " %s", si->Name);
    fprintf(stderr, "\n");
#endif
}

void watch_write(uint32_t a, uint8_t v)
{
    static uint32_t w = 1;
    if (w == 1) { const char *e = getenv("OT_WATCH"); w = e ? (uint32_t)strtoul(e, NULL, 16) : 0; }
    if (!w || (a != w && a != w + 1)) return;
    fprintf(stderr, "[watch] %05X = %02X\n", a, v);
    host_backtrace();
}
