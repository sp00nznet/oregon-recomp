/*
 * host.c - the modern machine's side: pictures to pcrecomp's shared presenter
 * (runtime/present, docs/PRESENT.md there), its keys and pad back as PC
 * scancodes, waveOut -- or, with --headless, none of that: frames are composed
 * offscreen, so a run never touches the desktop.
 *
 * Scripted input (--keys "ms:KEY,...") presses and releases keys at fixed
 * points in emulated time, which is how the harness walks the menus.
 */
#include "machine.h"
#include "lifted.h"
#include "present/present.h"
#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
#include <stddef.h>
#endif

#define FRAME_MAX (640 * 480)
static uint32_t frame[FRAME_MAX];             /* the game thread composes here */
static int fw = 320, fh = 200;                /* its size */

/* ---- the picture for the window: composed by the game's thread, shown by the window's */

#ifdef _WIN32
static CRITICAL_SECTION lock;
static uint32_t ready[FRAME_MAX], shown[FRAME_MAX];
static int rw, rh;

/* --sharp-text: the picture made here at the window's own size, the letters drawn last. */
static SharpPicture *sp_new, *sp_ready, *sp_shown;    /* the game's thread's, handed over, the window's */
static int sp_ok, frame_w = 640;
#define SP_SIZE(p) (offsetof(SharpPicture, g) + (p)->n * sizeof(SharpGlyph))

static int sharp_frame(present_frame *f)
{
    static uint32_t *out; static int ow, oh, os;
    int cw, ch, fresh = 0, sm = g_present.scale == PRESENT_SMOOTH ? 2 : g_present.scale == PRESENT_SHARP;
    if (!g_opt.sharp || g_present.scale == PRESENT_CRT || !sp_new) return 0;       /* the CRT look is of the 640x480 picture */
    present_client(&cw, &ch);
    int w = cw * 3 < ch * 4 ? cw : ch * 4 / 3, h = w * 3 / 4;
    if (g_present.scale == PRESENT_INTEGER) { w = w / 640 * 640; h = w * 3 / 4; }
    if (w <= 640) return 0;                              /* nothing to gain */
    EnterCriticalSection(&lock);
    int ok = sp_ok;
    if (ok && (SP_SIZE(sp_ready) != SP_SIZE(sp_shown) || memcmp(sp_ready, sp_shown, SP_SIZE(sp_ready)))) {
        memcpy(sp_shown, sp_ready, SP_SIZE(sp_ready)); fresh = 1;
    }
    LeaveCriticalSection(&lock);
    if (!ok) return 0;
    if (w != ow || h != oh || !out) { free(out); out = malloc((size_t)w * h * 4); ow = w; oh = h; fresh = 1; if (!out) return 0; }
    if (sm != os) { os = sm; fresh = 1; }
    if (fresh) sharp_draw(sp_shown, out, w, h, sm);
    *f = (present_frame){ .px = out, .w = w, .h = h, .bpp = 32 };
    return 1;
}

static int ot_frame(present_frame *f)
{
    if (sharp_frame(f)) { frame_w = f->w; return 1; }
    EnterCriticalSection(&lock);
    int w = rw, h = rh;
    memcpy(shown, ready, (size_t)w * h * 4);
    LeaveCriticalSection(&lock);
    if (!w) return 0;
    frame_w = w;
    *f = (present_frame){ .px = shown, .w = w, .h = h, .bpp = 32, .aspect_w = 4, .aspect_h = 3 };   /* 640x480; the text screen was as high */
    return 1;
}

/* The menu's items, after the presenter's. */
enum { M_SHARP = 1, M_SMOOTH };
static void ot_menu(void *m)
{
    AppendMenuA(m, MF_STRING | (g_opt.sharp ? MF_CHECKED : 0), M_SHARP, "Sharp text");
    AppendMenuA(m, MF_STRING | (g_opt.smooth ? MF_CHECKED : 0), M_SMOOTH, "Smooth trail");
}
static void ot_command(int id)
{
    if (id == M_SHARP) { g_opt.sharp = !g_opt.sharp; present_ini_set_int(present_title.section, "sharp_text", g_opt.sharp); }
    if (id == M_SMOOTH) { g_opt.smooth = !g_opt.smooth; present_ini_set_int(present_title.section, "smooth_trail", g_opt.smooth); }
}
void host_settings(void)
{
    g_opt.sharp = present_ini_int("display", "sharp_text", 0);
    g_opt.smooth = present_ini_int("display", "smooth_trail", 0);
}

static void ot_key(int sc, int down)
{
    static uint8_t held[512];
    int k = (sc & 0x7F) | ((sc & 0xFF00) ? 0x100 : 0);
    if (held[k] == !!down) return;            /* the game does its own repeat; nor a key-up whose press a menu took */
    held[k] = (uint8_t)down;
    if (k & 0x100) kbd_scancode(0xE0);
    kbd_scancode((uint8_t)((k & 0x7F) | (down ? 0 : 0x80)));
}

/* The game is played with the mouse; the hunt with the mouse too. */
static const char pad_defaults[] =
    "; The Oregon Trail Deluxe's pad: the left stick is the mouse. MOUSE1, MOUSE2, ENTER,\n"
    "; ESCAPE, F1..F12, A..Z, NONE and so on. Read at the start of the game.\n"
    "pointer = left_stick\n"
    "pointer_speed = 1\n"
    "a = MOUSE1\n"
    "b = MOUSE2\n"
    "x = SPACE\n"
    "y = ENTER\n"
    "lb = NONE\n"
    "rb = MOUSE1\n"
    "start = ENTER\n"
    "back = ESCAPE\n"
    "dpad_up = UPARROW\n"
    "dpad_down = DOWNARROW\n"
    "dpad_left = LEFTARROW\n"
    "dpad_right = RIGHTARROW\n"
    "lt = MOUSE2\n"
    "rt = MOUSE1\n"
    "stick_deadzone = 0.2\n";

/* The pointer: put where the player's is, picked up by the game's thread. */
static volatile int ptr_x, ptr_y, ptr_b, ptr_new;

static void ot_mouse(int x, int y, int buttons)
{
    EnterCriticalSection(&lock);
    ptr_x = x * 640 / frame_w; ptr_y = y * 640 / frame_w; ptr_b = buttons; ptr_new = 1;
    LeaveCriticalSection(&lock);
}

static int is_classic;                         /* what is changed in --classic is saved under [classic]: the player's settings stay */
static char player_mute[8];                    /* his [sound] mute, "" if he has none */

static void ot_mute(int on)
{
    g_opt.mute = on;
    if (!is_classic) return;
    present_ini_set_int(present_title.section, "mute", on);
    present_ini_set("sound", "mute", *player_mute ? player_mute : NULL);   /* the presenter has just written it there */
}

/* --classic: the game's picture, sharp, whatever the settings say. [classic] is written,
 * never read back into the picture: it always starts plain. */
void host_classic(void)
{
    g_present.scale = PRESENT_SHARP; g_present.look = 0; g_opt.sharp = g_opt.smooth = 0;
    present_ini_get("sound", "mute", "", player_mute, sizeof player_mute);
    present_title.section = "classic"; is_classic = 1;
}

present_hooks present_title = {
    .name = "The Oregon Trail Deluxe", .section = "display", .scale = PRESENT_SHARP,
    .frame = ot_frame, .key = ot_key, .mute = ot_mute, .mouse = ot_mouse,
    .menu = ot_menu, .command = ot_command,
};
#else
#error "Windows only so far (the presenter has an SDL2 side: pcrecomp docs/PRESENT.md)"
#endif

/* ---- the log and the test harness's files ---------------------------------- */

static FILE *wav_out;
static uint64_t wav_samples;

static void wav_header(FILE *f, uint32_t frames)
{
    uint32_t data = frames * 4, riff = 36 + data, fmt = 16, rate = AUDIO_RATE, br = AUDIO_RATE * 4;
    uint16_t pcm = 1, ch = 2, ba = 4, bits = 16;
    fseek(f, 0, SEEK_SET);
    fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
    fwrite(&fmt, 4, 1, f); fwrite(&pcm, 2, 1, f); fwrite(&ch, 2, 1, f); fwrite(&rate, 4, 1, f);
    fwrite(&br, 4, 1, f); fwrite(&ba, 2, 1, f); fwrite(&bits, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f);
}

/* The game's own frame, as a BMP. */
void host_snapshot(const char *path)
{
    static SharpPicture *sp; uint32_t *px = frame;
    int w, h;
    g_between = g_opt.smooth;
    vga_compose(frame, &fw, &fh); w = fw; h = fh;
    if (g_opt.shot_h && (sp || (sp = malloc(sizeof *sp))) && sharp_take(sp)) {
        h = g_opt.shot_h; w = h * 4 / 3; px = malloc((size_t)w * h * 4);
        if (!g_opt.sharp) { sp->n = 0; uint8_t *ix = malloc(640 * 480); vga_indices(ix, sp->pal); for (int i = 0; i < 640 * 480; i++) sp->px[i] = ix[i]; free(ix); }
        sharp_draw(sp, px, w, h, 1);
    }
    g_between = 0;
    FILE *f = fopen(path, "wb");
    if (!f) return;
    uint32_t img = (uint32_t)(w * h * 4);
    struct { uint32_t size, zero, off, hs; int32_t w, h; uint16_t planes, bpp; uint32_t comp, img, rest[4]; } b =
        { 54 + img, 0, 54, 40, w, -h, 1, 32, 0, img, { 0 } };
    fwrite("BM", 1, 2, f); fwrite(&b, 52, 1, f); fwrite(px, 4, (size_t)w * h, f);
    fclose(f);
    if (px != frame) free(px);
}

/* --shot-at "ms:file,...": frames at fixed points in emulated time */
static void shots_due(uint64_t now)
{
    static uint64_t next;
    if (g_opt.every > 0 && now >= next) {
        char e[300]; snprintf(e, sizeof e, "%s/f%07.0f.bmp", g_opt.everydir, next * 1000.0 / PIT_HZ);
        host_snapshot(e);
        next += (uint64_t)(g_opt.every * PIT_HZ / 1000);
    }
    static const char *p;
    static int init;
    if (!init) { init = 1; p = g_opt.shots; }
    while (p && *p) {
        double ms; char path[260]; int n = 0;
        if (sscanf(p, "%lf:%259[^,]%n", &ms, path, &n) < 2) { p = NULL; return; }
        if (now < (uint64_t)(ms * PIT_HZ / 1000.0)) return;
        host_snapshot(path);
        p += n; if (*p == ',') p++;
    }
}

/* ---- scripted keys ----------------------------------------------------------- */

typedef struct { uint64_t at; int16_t sc; uint8_t up; int16_t x, y; } KeyEv;      /* sc 200h: the mouse, at x,y */
static KeyEv kev[8192];
static int nkev, kev_i;

static int key_by_name(const char *s)
{
    static const struct { const char *n; int sc; } t[] = {
        {"ESC",1},{"ENTER",0x1C},{"SPACE",0x39},{"UP",0x48|0x100},{"DOWN",0x50|0x100},
        {"LEFT",0x4B|0x100},{"RIGHT",0x4D|0x100},{"CTRL",0x1D},{"ALT",0x38},{"SHIFT",0x2A},
        {"TAB",0x0F},{"BKSP",0x0E},{"Y",0x15},{"N",0x31},{"F1",0x3B},{"F2",0x3C},{"F3",0x3D},
        {"F4",0x3E},{"F5",0x3F},{"F6",0x40},{"F7",0x41},{"F8",0x42},{"F9",0x43},{"F10",0x44},
        {"MINUS",0x0C},{"EQUALS",0x0D},{"KP5",0x4C},{"KPPLUS",0x4E},{"KPMINUS",0x4A},{"INS",0x52},{"DEL",0x53},
        {"LBRACKET",0x1A},{"RBRACKET",0x1B},{"COMMA",0x33},{"PERIOD",0x34},{"KP8",0x48},{"KP2",0x50},{"KP4",0x4B},{"KP6",0x4D},{"1",2},{"2",3},{"3",4},{"4",5},{"5",6},{"6",7},{"7",8},{"8",9},{"9",10},{"0",11},
        {"Q",0x10},{"W",0x11},{"E",0x12},{"R",0x13},{"T",0x14},{"U",0x16},{"I",0x17},{"O",0x18},{"P",0x19},
        {"A",0x1E},{"S",0x1F},{"D",0x20},{"F",0x21},{"G",0x22},{"H",0x23},{"J",0x24},{"K",0x25},{"L",0x26},
        {"Z",0x2C},{"X",0x2D},{"C",0x2E},{"V",0x2F},{"B",0x30},{"M",0x32},
        {NULL,0}};
    for (int i = 0; t[i].n; i++) if (!_stricmp(s, t[i].n)) return t[i].sc;
    return (int)strtol(s, NULL, 16);
}

static void press(int sc, int down)
{
    if (sc & 0x100) kbd_scancode(0xE0);
    kbd_scancode((uint8_t)((sc & 0x7F) | (down ? 0 : 0x80)));
}

static void point(int x, int y, int b)
{
    if (g_opt.texts) fprintf(stderr, "[point] %d,%d %d\n", x, y, b);
    mouse_abs((x + 0.5) / 640, (y + 0.5) / 480, b);
}

static void keys_parse(void)
{
    const char *p = g_opt.keys;
    while (p && *p && nkev < 8188) {
        char name[32]; double ms; int hold = 120, n = 0;
        if (sscanf(p, "%lf:%31[^,]%n", &ms, name, &n) < 2) break;
        char *h = strchr(name, '+');            /* KEY+holdms */
        if (h) { *h = 0; hold = atoi(h + 1); }
        uint64_t at = (uint64_t)(ms * PIT_HZ / 1000.0);
        int sc, x = 0, y = 0;
        if (sscanf(name, "CLICK@%d;%d", &x, &y) == 2) {              /* there, and pressed a little later */
            sc = 0x200;
            kev[nkev++] = (KeyEv){ at - (uint64_t)(0.1 * PIT_HZ), (int16_t)sc, 1, (int16_t)x, (int16_t)y };
        } else sc = key_by_name(name);
        if (!sc) fatal("--keys: no key called %s", name);
        kev[nkev++] = (KeyEv){ at, (int16_t)sc, 0, (int16_t)x, (int16_t)y };
        kev[nkev++] = (KeyEv){ at + (uint64_t)(hold * PIT_HZ / 1000.0), (int16_t)sc, 1, (int16_t)x, (int16_t)y };
        p += n; if (*p == ',') p++;
    }
    /* sort by time (insertion; small) */
    for (int i = 1; i < nkev; i++)
        for (int j = i; j > 0 && kev[j].at < kev[j - 1].at; j--) { KeyEv t = kev[j]; kev[j] = kev[j - 1]; kev[j - 1] = t; }
}

static void keys_due(void)
{
    while (kev_i < nkev && kev[kev_i].at <= pit_now()) {
        int sc = kev[kev_i].sc;
        if (sc == 0x200) point(kev[kev_i].x, kev[kev_i].y, !kev[kev_i].up);
        else press(sc, !kev[kev_i].up);
        kev_i++;
    }
}

/* ---- --drive: played by another program ------------------------------------- *
 *
 * One command a line on stdin; the game stands still while it waits for one, so
 * what comes out never depends on how fast the other side thinks:
 *   run MS                 go on for that much game time, then answer "ready <ms>"
 *   until MS               the same, but stop at the first string the game writes
 *   mouse X Y BUTTONS      put the pointer there (1 left, 2 right)
 *   down KEY, up KEY       a key, by its name in key_by_name
 *   shot FILE.bmp          the frame now
 *   peek SEG OFF N         N bytes of memory (hex; SEG D is the game's data segment, S its stack)
 *   hash                   the PC's whole memory and its picture, as one number: two runs that agree are the same game
 *   quit
 * Every string the game writes comes out as "text X Y string". */
static uint64_t drive_to;
static int drive_until;

void host_text(CPU *cpu)                      /* pascal: string far*, x, y */
{
    char t[200]; int n = 0;
    if (!g_opt.drive && !g_opt.texts) return;
    uint16_t y = mem_read16(cpu, cpu->ss, (uint16_t)(cpu->sp + 4)), x = mem_read16(cpu, cpu->ss, (uint16_t)(cpu->sp + 6));
    uint16_t o = mem_read16(cpu, cpu->ss, (uint16_t)(cpu->sp + 8)), s = mem_read16(cpu, cpu->ss, (uint16_t)(cpu->sp + 10));
    for (uint8_t ch; n < 199 && (ch = mem_read8(cpu, s, (uint16_t)(o + n))) != 0; ) t[n++] = ch >= 32 && ch < 127 ? (char)ch : '?';
    t[n] = 0;
    fprintf(g_opt.drive ? stdout : stderr, "text %d %d %s\n", (int16_t)x, (int16_t)y, t);
    if (drive_until) { drive_until = 0; drive_to = pit_now(); }
}

static void drive_due(void)
{
    char l[400], a[260];
    int x, y, b;
    if (!g_opt.drive || pit_now() < drive_to) return;
    printf("ready %.0f\n", pit_now() * 1000.0 / PIT_HZ); fflush(stdout);
    while (pit_now() >= drive_to) {
        if (!fgets(l, sizeof l, stdin)) { g_quit = 1; return; }
        drive_until = 0;
        if (sscanf(l, "run %d", &x) == 1) drive_to = pit_now() + (uint64_t)(x * PIT_HZ / 1000) + 1;
        else if (sscanf(l, "until %d", &x) == 1) { drive_to = pit_now() + (uint64_t)(x * PIT_HZ / 1000) + 1; drive_until = 1; }
        else if (sscanf(l, "mouse %d %d %d", &x, &y, &b) == 3) point(x, y, b);
        else if (sscanf(l, "down %259s", a) == 1) press(key_by_name(a), 1);
        else if (sscanf(l, "up %259s", a) == 1) press(key_by_name(a), 0);
        else if (sscanf(l, "shot %259[^\r\n]", a) == 1) host_snapshot(a);
        else if (sscanf(l, "peek %259s %x %d", a, &x, &b) == 3) {
            unsigned seg = !strcmp(a, "D") ? LOAD_SEG + g_prog->dgroup : !strcmp(a, "S") ? g_cpu.ss : (unsigned)strtoul(a, NULL, 16);
            printf("peek ");
            for (int i = 0; i < b; i++) printf("%02X", g_cpu.mem[(seg * 16 + (unsigned)(x + i)) & 0xFFFFF]);
            printf("\n");
        }
        else if (!strncmp(l, "hash", 4)) {
            uint64_t v = 0xCBF29CE484222325u;
            for (uint32_t i = 0; i < 0x100000; i++) v = (v ^ g_cpu.mem[i]) * 0x100000001B3u;
            vga_compose(frame, &fw, &fh);
            for (int i = 0; i < fw * fh; i++) v = (v ^ frame[i]) * 0x100000001B3u;
            printf("hash %016llX\n", (unsigned long long)v);
        }
        else if (!strncmp(l, "quit", 4)) { g_quit = 1; return; }
        else printf("what? %s", l);
    }
}

/* ---- sound -------------------------------------------------------------- */

/* waveOut: a ring the main thread fills and a few buffers cycling under it */
#define WBUF 8
#define WLEN 1024
static HWAVEOUT wout;
static WAVEHDR whdr[WBUF];
static int16_t wdata[WBUF][WLEN * 2];
static int wfill, wcur;

static void wave_open(void)
{
    WAVEFORMATEX f = { WAVE_FORMAT_PCM, 2, AUDIO_RATE, AUDIO_RATE * 4, 4, 16, 0 };
    if (waveOutOpen(&wout, WAVE_MAPPER, &f, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) { wout = NULL; return; }
    for (int i = 0; i < WBUF; i++) {
        whdr[i].lpData = (LPSTR)wdata[i]; whdr[i].dwBufferLength = WLEN * 4;
        waveOutPrepareHeader(wout, &whdr[i], sizeof whdr[i]);
        whdr[i].dwFlags |= WHDR_DONE;
    }
}

static void wave_push(const int16_t *s, int frames)
{
    while (frames > 0) {
        WAVEHDR *h = &whdr[wcur];
        if (!(h->dwFlags & WHDR_DONE)) return;       /* all queued: drop rather than block */
        int n = WLEN - wfill; if (n > frames) n = frames;
        memcpy(&wdata[wcur][wfill * 2], s, n * 4);
        wfill += n; s += n * 2; frames -= n;
        if (wfill == WLEN) {
            h->dwFlags &= ~WHDR_DONE;
            waveOutWrite(wout, h, sizeof *h);
            wfill = 0; wcur = (wcur + 1) % WBUF;
        }
    }
}

void host_audio(const int16_t *s, int frames)
{
    if (wav_out) { fwrite(s, 4, frames, wav_out); wav_samples += frames; }
    static const int16_t quiet[2048 * 2];                 /* audio.c renders at most 2048 at a time */
    if (wout) wave_push(g_opt.mute ? quiet : s, frames);  /* a --wav still gets the sound */
}

/* ---- once per poll ----------------------------------------------------------- */

/* --sound: OT.CNF as the game's own setup writes it, 44 bytes: the digital driver's
 * name in 20, the music driver's in 20, then two words it reads as they are. */
static void ot_cnf(void)
{
    static const char *const t[][3] = { { "sb", "SBLASTER.COM", "SBFM.ADV" }, { "adlib", "ADLIB.COM", "ADLIB.ADV" },
                                        { "speaker", "IBMSND.COM", "PCSPKR.ADV" }, { "none", "NOSOUND", "NOSOUND" } };
    uint8_t b[44] = { 0 };
    if (!g_opt.sound) return;
    for (int i = 0; i < 4; i++) if (!strcmp(g_opt.sound, t[i][0])) { strcpy((char *)b, t[i][1]); strcpy((char *)b + 20, t[i][2]); }
    b[40] = 1; b[42] = 0x3C;
    char p[512]; snprintf(p, sizeof p, "%s/OT.CNF", g_opt.savedir);
    FILE *f = fopen(p, "wb");
    if (f) { fwrite(b, 1, sizeof b, f); fclose(f); }
}

void host_init(void)
{
    InitializeCriticalSection(&lock);
    keys_parse();
    ot_cnf();
    if (!g_opt.headless) { sp_new = calloc(1, sizeof *sp_new); sp_ready = calloc(1, sizeof *sp_ready); sp_shown = calloc(1, sizeof *sp_shown); }
    if (g_opt.wav && (wav_out = fopen(g_opt.wav, "wb")) != NULL) wav_header(wav_out, 0);
    if (!g_opt.headless) { g_opt.mute |= g_present.muted; wave_open(); }
}

/* the window's thread, before it opens */
void host_pad(void) { present_pad_keys(pad_defaults); }

void host_frame(void)
{
    static uint64_t last;
    keys_due();
    drive_due();
    if (ptr_new) {
        EnterCriticalSection(&lock);
        int x = ptr_x, y = ptr_y, b = ptr_b; ptr_new = 0;
        LeaveCriticalSection(&lock);
        point(x, y, b);
    }
    uint64_t now = pit_now(), f = vga_frames();
    shots_due(now);
    if (g_quit || (g_opt.seconds > 0 && now >= (uint64_t)(g_opt.seconds * PIT_HZ))) host_quit();
    if (g_opt.headless || f == last) return;
    last = f;                                 /* once per refresh, right after its retrace */
    g_between = g_opt.smooth;
    vga_compose(frame, &fw, &fh);
    int sharp = g_opt.sharp && sharp_take(sp_new);
    g_between = 0;
    EnterCriticalSection(&lock);
    sp_ok = sharp;
    if (sharp) memcpy(sp_ready, sp_new, SP_SIZE(sp_new));
    memcpy(ready, frame, (size_t)fw * fh * 4);
    rw = fw; rh = fh;
    LeaveCriticalSection(&lock);
}

void host_shutdown(void)
{
    char t[120]; sharp_note(t, sizeof t); fprintf(stderr, "[letters] %s\n", t);
    if (wav_out) { wav_header(wav_out, (uint32_t)wav_samples); fclose(wav_out); wav_out = NULL; }
    if (wout) { waveOutReset(wout); waveOutClose(wout); }
}
