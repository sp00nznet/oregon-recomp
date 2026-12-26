/*
 * machine.h - the DOS machine under the lifted game: shared state between
 * src/*.c. The generated code never includes this; it sees lifted.h only.
 */
#pragma once
#include "lifted.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef _WIN32                       /* Linux, macOS: the few MSVC names, POSIX underneath */
#include <strings.h>
#include <sys/stat.h>
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#define _popen popen
#define _pclose pclose
#define _mkdir(p) mkdir((p), 0755)
#endif

extern CPU g_cpu;
extern const Program *g_prog;          /* the program running now */

typedef struct {
    const char *datadir;      /* the game's files (read) */
    const char *savedir;      /* what the game writes: scores, a saved game, settings */
    int headless;             /* no window: render offscreen */
    double seconds;           /* stop after this long (0 = never) */
    const char *keys;         /* scripted input: "ms:key,ms:key" */
    int drive;                /* --drive: commands on stdin (host.c) */
    int clock;                /* --clock N: headless, N seconds later than noon */
    int texts;                /* --texts: log what the game writes on the screen */
    const char *shots;        /* --shot-at "ms:file.bmp,..." */
    const char *wav;          /* --wav out.wav: the audio, no ffmpeg needed */
    int mute;
    const char *sound;        /* --sound: write this into OT.CNF */
    char args[126];           /* --args: the game's own command line */
    int trace;                /* RECOMP_TRACE-ish logging of DOS calls */
    int every; const char *everydir;      /* --shot-every */
    int sharp;                /* --sharp-text: sharp.c */
    int smooth;               /* --smooth: smooth.c */
    int shot_h;               /* --shot-height: screenshots as the window would show them, this high */
    int realtime;             /* headless, but on the wall clock */
} Options;
extern Options g_opt;

uint64_t host_us(void);
void     trace(const char *fmt, ...);
void     fatal(const char *fmt, ...);

/* dos.c */
void dos_boot(CPU *cpu, const Program *p);
void dos_exit(int code);              /* the program is over: longjmps back to main */
extern int g_quit;                    /* the window closed */
void host_quit(void);                 /* the player closed the window, or --seconds is up */
uint16_t bios_stub_seg(void);
int  bios_builtin(CPU *cpu, unsigned num);   /* the BIOS/DOS behind an unhooked vector */
void bios_key_push(uint8_t scan, uint8_t ascii);
/* the mouse (INT 33h): the pointer's place in the picture, 0..1 each way, and its buttons */
void mouse_abs(double fx, double fy, int buttons);
void mouse_where(int *x, int *y);
void mouse_deliver(CPU *cpu);         /* the driver's interrupt: the game's own handler, if anything happened */

/* machine.c: PIC, PIT, keyboard controller, speaker, IRQ delivery */
void machine_init(void);
void machine_new_program(void);
void kbd_scancode(uint8_t sc);        /* from the host: one byte of a make/break */
int  machine_port_in(uint16_t port, uint8_t *v);
int  machine_port_out(uint16_t port, uint8_t v);
void call_vector(CPU *cpu, unsigned vec);    /* run whatever is in the IVT, as INT would */
uint64_t pit_now(void);               /* emulated time in PIT ticks (1.193182 MHz) */
uint64_t emu_us(void);
void machine_report(void);
#define PIT_HZ 1193182.0

/* vga.c */
void vga_init(void);
uint64_t vga_frames(void);            /* vertical retraces so far */
void vga_set_mode(int m);
int  vga_mode(void);
int  vga_port_in(uint16_t port, uint8_t *v);
int  vga_port_out(uint16_t port, uint8_t v);
void vga_dac_set(int i, uint8_t r, uint8_t g, uint8_t b);
void vga_set_bank(unsigned kb);       /* VESA window A, and where it is */
unsigned vga_bank(void);
void vga_attr_set(int i, uint8_t v);
uint8_t vga_attr_get(int i);
void vga_dac_get(int i, uint8_t *r, uint8_t *g, uint8_t *b);
void vga_compose(uint32_t *out, int *w, int *h);
int  vga_indices(uint8_t *out, uint32_t pal[256]);
uint8_t vga_pixel(int x, int y);

/* sharp.c: the game's letters drawn again at the window's size */
typedef struct { int16_t x, y, shape; uint8_t fg; } SharpGlyph;
#define SHARP_MAX 3000
typedef struct {
    uint16_t px[640 * 480];           /* the picture without its letters; 100h: something is over a letter here */
    uint32_t pal[256];
    int n; SharpGlyph g[SHARP_MAX];
} SharpPicture;
int  sharp_take(SharpPicture *p);                                    /* the game's thread; 0: no such picture now */
void sharp_draw(const SharpPicture *p, uint32_t *out, int w, int h, int smooth);   /* 0 nearest, 1 sharp-bilinear, 2 bilinear */

/* smooth.c: the trail's ground between the game's steps */
extern int g_between;
void smooth_apply(uint8_t *idx);
void sharp_note(char *t, int n);                                     /* how many letters it has seen, for the log */
extern int g_recomp_tick_budget;

/* audio.c: OPL2 (opl.cpp), Sound Blaster DSP + 8237 DMA, PC speaker */
void audio_init(void);
void audio_advance(uint64_t pit_ticks);    /* render up to this emulated time */
int  audio_port_in(uint16_t port, uint8_t *v);
int  audio_port_out(uint16_t port, uint8_t v);
void audio_speaker(int gate, uint16_t divisor);
int  sb_irq_pending(void);
int  sb_irq_line(void);
void sb_irq_ack(void);

/* host.c: window or offscreen, input, presentation, recording */
void host_init(void);
void host_frame(void);                /* present + pump, at most once per refresh */
void host_audio(const int16_t *stereo, int frames);
void host_shutdown(void);
void host_pad(void);
void host_classic(void);
void host_settings(void);             /* ours, from the presenter's ini */
#define AUDIO_RATE 49716              /* the OPL2's own rate: 3.579545 MHz / 72 */
