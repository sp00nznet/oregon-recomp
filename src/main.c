/*
 * main.c - The Oregon Trail Deluxe, lifted.
 *
 *   oregon [options]
 *
 *   --data DIR        the player's own copy (default: game)
 *   --save DIR        what the game writes (default: saves)
 *   --16              the game's -16: 16 colors, as on a VGA with no VESA
 *   --configure       the game's own sound setup (its -CONFIGURE)
 *   --args "..."      anything else for the game's command line
 *   --sound WHAT      sb, adlib, speaker or none, kept in OT.CNF
 *   --classic         the picture as it was: the plain scaling, whatever the settings say
 *   --sharp-text 0|1  the letters at the window's own resolution (F10's menu keeps it)
 *   --smooth 0|1      the trail's ground moves between the game's steps (kept by the same menu)
 *   --shot-height N   screenshots as a window N pixels high shows them
 *   --headless        no window, no audio device, as fast as it goes
 *   --realtime        headless, but held to the wall clock
 *   --clock N         headless: start N seconds after noon (another draw of the random numbers)
 *   --seconds N       quit after N seconds of emulated time
 *   --watchdog N      end the process after N seconds of real time, whatever it does
 *   --keys LIST       scripted input: "ms:KEY[+holdms],..."; ms:CLICK@x;y is the mouse
 *   --keyfile FILE    the same, from a file
 *   --drive           take commands on stdin (src/host.c), what tests/journey.py does
 *   --texts           log every string the game writes on the screen
 *   --mute            silence (so does PCRECOMP_MUTE=1)
 *   --trace           log DOS calls to stderr
 *   --shot FILE.bmp   write the last frame at exit
 *   --shot-at LIST    frames at emulated times: "ms:file.bmp,..."
 *   --shot-every MS DIR   a frame every MS ms: DIR/f0000000.bmp and so on (the time in ms)
 *   --wav OUT.wav     write the audio
 * and the window's own (pcrecomp docs/PRESENT.md): --scale, --look,
 * --fullscreen, --windowed, --vsync, --gdi, --no-pad.
 */
#include "machine.h"
#include "present/present.h"
#include <setjmp.h>
#include <stdarg.h>
#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#include <process.h>
#endif

Options g_opt;
extern jmp_buf g_exit_jmp;
extern int g_exit_code;
void host_snapshot(const char *path);

extern const Program ot_program;
static const char *shot;

void trace(const char *fmt, ...)
{
    if (!g_opt.trace) return;
    va_list ap; va_start(ap, fmt); vfprintf(stderr, fmt, ap); va_end(ap);
}

void fatal(const char *fmt, ...)
{
    va_list ap; va_start(ap, fmt);
    fprintf(stderr, "error: "); vfprintf(stderr, fmt, ap); fprintf(stderr, "\n");
    va_end(ap);
    exit(1);
}

/* The text screen when a program ends, where its last message is. */
static void text_screen(void)
{
    for (int r = 0; r < 25; r++) {
        char line[81]; int n = 0;
        for (int x = 0; x < 80; x++) { uint8_t ch = g_cpu.mem[0xB8000 + (r * 80 + x) * 2]; line[n++] = ch >= 32 && ch < 127 ? ch : ' '; }
        while (n && line[n - 1] == ' ') n--;
        line[n] = 0; if (n) fprintf(stderr, "[text] %s\n", line);
    }
}

static void run_program(void)
{
    const Program *p = &ot_program;
    dos_boot(&g_cpu, p);
    if (!setjmp(g_exit_jmp)) {
        uint32_t entry = (uint32_t)p->entry_cs * 16 + p->entry_ip;
        for (unsigned i = 0; i < p->nfuncs; i++)
            if (p->funcs[i].addr == entry) { p->funcs[i].fn(&g_cpu); break; }
        fprintf(stderr, "[dos] the program returned without exiting\n");
    }
    fprintf(stderr, "[dos] %s\n", g_quit ? "stopped" : "exit");
    if (vga_mode() == 3) text_screen();
    machine_report();
    if (shot) host_snapshot(shot);
    if (getenv("OT_MEMDUMP")) {         /* debugging: conventional memory at exit */
        FILE *f = fopen(getenv("OT_MEMDUMP"), "wb");
        if (f) { fwrite(g_cpu.mem, 1, 0x100000, f); fclose(f); }
    }
}

#ifdef _WIN32
static LONG CALLBACK crashed(EXCEPTION_POINTERS *e)
{
    DWORD c = e->ExceptionRecord->ExceptionCode;
    if ((c & 0xF0000000) != 0xC0000000) return EXCEPTION_CONTINUE_SEARCH;
    fprintf(stderr, "[crash] %08lX at %p (image +%lX), guest %s ss:sp %04X:%04X ds %04X es %04X\n", c,
            e->ExceptionRecord->ExceptionAddress,
            (unsigned long)((char *)e->ExceptionRecord->ExceptionAddress - (char *)GetModuleHandleA(NULL)),
            "ot", g_cpu.ss, g_cpu.sp, g_cpu.ds, g_cpu.es);
    fflush(NULL);
    TerminateProcess(GetCurrentProcess(), 4);
    return EXCEPTION_CONTINUE_SEARCH;
}

static unsigned __stdcall game_thread(void *unused)
{
    (void)unused;
    { ULONG keep = 65536; SetThreadStackGuarantee(&keep); }
    run_program();
    present_close();
    return 0;
}

static unsigned __stdcall watchdog(void *ms)
{
    Sleep((DWORD)(uintptr_t)ms);
    fprintf(stderr, "[watchdog] time is up\n");
    machine_report();
#ifdef RECOMP_TRACE
    { void recomp_trace_dump(const char *); recomp_trace_dump("watchdog"); }
#endif
    fflush(NULL);
    TerminateProcess(GetCurrentProcess(), 3);
    return 0;
}
#endif

static void game_arg(const char *a)
{
    size_t n = strlen(g_opt.args);
    snprintf(g_opt.args + n, sizeof g_opt.args - n, "%s%s", n ? " " : "", a);
}

int main(int argc, char **argv)
{
    const char *m = getenv("PCRECOMP_MUTE");
    int classic = 0;
    setvbuf(stderr, NULL, _IONBF, 0);            /* into a file it came in blocks, and a crash lost the last one */
    g_opt.datadir = "game"; g_opt.savedir = "saves";
    if (m && *m && *m != '0') g_opt.mute = 1;
    present_load_settings();
    host_settings();
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        const char *v = (i + 1 < argc) ? argv[i + 1] : NULL;
        if (!strcmp(a, "--data") && v) { g_opt.datadir = v; i++; }
        else if (!strcmp(a, "--save") && v) { g_opt.savedir = v; i++; }
        else if (!strcmp(a, "--headless")) g_opt.headless = 1;
        else if (!strcmp(a, "--seconds") && v) { g_opt.seconds = atof(v); i++; }
#ifdef _WIN32
        else if (!strcmp(a, "--watchdog") && v) {
            _beginthreadex(NULL, 0, watchdog, (void *)(uintptr_t)(atof(v) * 1000), 0, NULL); i++;
        }
#endif
        else if (!strcmp(a, "--keys") && v) { g_opt.keys = v; i++; }
        else if (!strcmp(a, "--drive")) g_opt.drive = 1;
        else if (!strcmp(a, "--texts")) g_opt.texts = 1;
        else if (!strcmp(a, "--clock") && v) { g_opt.clock = atoi(v); i++; }
        else if (!strcmp(a, "--16")) game_arg("-16");
        else if (!strcmp(a, "--configure")) game_arg("-CONFIGURE");
        else if (!strcmp(a, "--args") && v) { game_arg(v); i++; }
        else if (!strcmp(a, "--shot-at") && v) { g_opt.shots = v; i++; }
        else if (!strcmp(a, "--wav") && v) { g_opt.wav = v; i++; }
        else if (!strcmp(a, "--sharp-text") && v) { g_opt.sharp = atoi(v); i++; }
        else if (!strcmp(a, "--smooth") && v) { g_opt.smooth = atoi(v); i++; }
        else if (!strcmp(a, "--shot-height") && v) { g_opt.shot_h = atoi(v); i++; }
        else if (!strcmp(a, "--mute")) g_opt.mute = 1;
        else if (!strcmp(a, "--trace")) g_opt.trace = 1;
        else if (!strcmp(a, "--realtime")) g_opt.realtime = 1;
        else if (!strcmp(a, "--shot") && v) { shot = v; i++; }
        else if (!strcmp(a, "--sound") && v) { g_opt.sound = v; i++; }
        else if (!strcmp(a, "--classic")) classic = 1;
        else if (!strcmp(a, "--shot-every") && i + 2 < argc) { g_opt.every = atoi(v); g_opt.everydir = argv[i + 2]; i += 2; }
        else if (!strcmp(a, "--keyfile") && v) {
            static char text[1 << 18];
            FILE *f = fopen(v, "rb");
            if (!f) { fprintf(stderr, "--keyfile: no %s\n", v); return 2; }
            size_t n = fread(text, 1, sizeof text - 1, f), k = 0; fclose(f);
            for (size_t j = 0; j < n; j++) if (!strchr(" \r\n\t", text[j])) text[k++] = text[j];
            text[k] = 0; g_opt.keys = text; i++;
        }
        else if (!present_arg(argc, argv, &i)) { fprintf(stderr, "unknown option %s (see the top of src/main.c)\n", a); return 2; }
    }
    if (g_opt.sound && strcmp(g_opt.sound, "sb") && strcmp(g_opt.sound, "adlib") && strcmp(g_opt.sound, "speaker") && strcmp(g_opt.sound, "none")) { fprintf(stderr, "--sound: sb, adlib, speaker or none\n"); return 2; }
    if (classic) host_classic();
    _mkdir(g_opt.savedir);
#ifdef _WIN32
    { ULONG keep = 65536; SetThreadStackGuarantee(&keep); }
    timeBeginPeriod(1);                  /* the frame pace waits in 1 ms steps */
    AddVectoredExceptionHandler(1, crashed);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
#endif

    if (cpu_alloc_mem(&g_cpu) != 0) return 1;
    vga_init();
    audio_init();
    machine_init();
    host_init();
#ifdef _WIN32
    if (!g_opt.headless) {              /* the window on this thread, the game on its own */
        HANDLE t = (HANDLE)_beginthreadex(NULL, 64 << 20, game_thread, NULL, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
        host_pad();
        present_run();
        g_quit = 1;                     /* recomp_tick sees it */
        if (WaitForSingleObject(t, 8000) != WAIT_OBJECT_0) fprintf(stderr, "[host] the game did not stop\n");
    } else
#endif
        run_program();
    host_shutdown();
    return 0;
}
