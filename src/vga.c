/*
 * vga.c - the display The Oregon Trail Deluxe draws on, through the Genus GX library.
 *
 * Two pictures, both 640x480. With 512 KB on the card and a VESA BIOS the game
 * asks for mode 101h, 256 colors, one byte a pixel through a 64 KB window at A000
 * that INT 10h/4F05h moves. With -16, or without VESA, it is BIOS mode 12h: 16
 * colors in four bit planes behind one address, with the latches, write modes and
 * bit mask of the graphics controller.
 *
 * VRAM is stored interleaved, vram[offset*4 + plane]; in 256 colors it is plain bytes.
 */
#include "machine.h"

static uint8_t vram[0x100000];          /* 1 MB, as a VESA card of 1992 had */
static uint32_t bank;                    /* where the window at A000 is, in 256 colors */
static uint8_t latch[4];
static uint8_t seq[8], gc[16], crtc[32], attr[32];
static uint8_t seq_i, gc_i, crtc_i, attr_i, attr_flip;
static uint8_t dac[256][3], dac_wi, dac_ri, dac_wc, dac_rc, dac_mask = 0xFF;
static int mode = 3;                 /* BIOS mode: 3 text, 0x12 planar, 0x13 320x200, 0x101 VESA */
static int chain4 = 0;
static uint8_t misc_out = 0x63;

uint8_t *vga_text_mem(void) { return g_cpu.mem + 0xB8000; }

static inline int chained(void) { return (seq[4] & 8) != 0; }

/* What the BIOS leaves in the DAC: the 64 EGA colors for text and 16 colors, or
 * the 16 with grays behind them for 256 (the game sets every one it uses). */
static void default_palette(void)
{
    memset(dac, 0, sizeof dac);
    for (int i = 0; i < 64; i++) {
        dac[i][0] = (uint8_t)((i & 4 ? 42 : 0) + (i & 32 ? 21 : 0));
        dac[i][1] = (uint8_t)((i & 2 ? 42 : 0) + (i & 16 ? 21 : 0));
        dac[i][2] = (uint8_t)((i & 1 ? 42 : 0) + (i & 8 ? 21 : 0));
    }
    dac_mask = 0xFF;
}

void vga_set_mode(int m)             /* 101h for the VESA one; bit 7 of a BIOS number keeps the memory */
{
    int keep = m < 0x100 && (m & 0x80);
    mode = m < 0x100 ? m & 0x7F : m;
    memset(seq, 0, sizeof seq); memset(gc, 0, sizeof gc); memset(crtc, 0, sizeof crtc);
    bank = 0;
    seq[2] = 0x0F;
    gc[8] = 0xFF;
    gc[6] = 0x05;
    for (int i = 0; i < 16; i++) attr[i] = (uint8_t)(mode == 0x12 || mode == 3 ? (i < 8 ? (i == 6 ? 0x14 : i) : 0x30 + i) : i);
    attr[0x10] = 0x01; attr[0x14] = 0;
    if (mode == 3) {
        attr[0x10] = 0x0C;
        crtc[0x09] = 0x0F;
        if (!keep) {
            uint8_t *t = vga_text_mem();
            for (int i = 0; i < 80 * 25; i++) { t[i * 2] = ' '; t[i * 2 + 1] = 7; }
        }
    } else {
        if (mode != 0x12) { seq[4] = 0x0E; attr[0x10] = 0x41; gc[5] = 0x40; }
        crtc[0x13] = mode == 0x101 ? 80 : 40;         /* a row, in units of 8 bytes, or of 2 a plane */
        crtc[0x18] = 0xFF; crtc[0x17] = 0xE3;
        if (!keep) memset(vram, 0, sizeof vram);
    }
    default_palette();
    g_cpu.mem[0x449] = (uint8_t)(mode & 0x7F);
    chain4 = chained();
}

void vga_set_bank(unsigned kb) { bank = kb * 1024u & (sizeof vram - 1); }
unsigned vga_bank(void) { return bank / 1024; }

int vga_mode(void) { return mode; }

void vga_init(void) { vga_set_mode(3); }

/* ---- CPU access to A000-AFFF ------------------------------------------- */

int recomp_mem_write8(CPU *cpu, uint32_t a, uint8_t v)
{
#ifdef OT_DEBUG
    { void watch_write(uint32_t, uint8_t); watch_write(a, v); }
#endif
    if (a - 0xA0000u >= 0x10000u) return 0;
    (void)cpu;
    uint32_t off = a - 0xA0000u;
    if (chain4) { vram[(bank + off) & (sizeof vram - 1)] = v; return 1; }
    uint8_t mask = seq[2] & 0x0F;
    uint8_t *p = &vram[off * 4];
    int wmode = gc[5] & 3;
    if (wmode == 0 && !(gc[1] & 0x0F) && !(gc[3]) && gc[8] == 0xFF) {
        if (mask & 1) p[0] = v;
        if (mask & 2) p[1] = v;
        if (mask & 4) p[2] = v;
        if (mask & 8) p[3] = v;
        return 1;
    }
    if (wmode == 1) {
        for (int i = 0; i < 4; i++) if (mask & (1 << i)) p[i] = latch[i];
        return 1;
    }
    uint8_t rot = gc[3] & 7, fn = (gc[3] >> 3) & 3, bm = gc[8];
    uint8_t r = (uint8_t)((v >> rot) | (v << (8 - rot)));
    if (wmode == 3) { bm &= r; }
    for (int i = 0; i < 4; i++) {
        if (!(mask & (1 << i))) continue;
        uint8_t d;
        if (wmode == 2)       d = (v & (1 << i)) ? 0xFF : 0;
        else if (wmode == 3)  d = (gc[0] & (1 << i)) ? 0xFF : 0;
        else                  d = (gc[1] & (1 << i)) ? ((gc[0] & (1 << i)) ? 0xFF : 0) : r;
        switch (fn) {
        case 1: d &= latch[i]; break;
        case 2: d |= latch[i]; break;
        case 3: d ^= latch[i]; break;
        }
        p[i] = (uint8_t)((d & bm) | (latch[i] & ~bm));
    }
    return 1;
}

int recomp_mem_read8(CPU *cpu, uint32_t a, uint8_t *out)
{
    if (a - 0xA0000u >= 0x10000u) return 0;
    (void)cpu;
    uint32_t off = a - 0xA0000u;
    if (chain4) { *out = vram[(bank + off) & (sizeof vram - 1)]; return 1; }
    uint8_t *p = &vram[off * 4];
    latch[0] = p[0]; latch[1] = p[1]; latch[2] = p[2]; latch[3] = p[3];
    if (gc[5] & 8) {                                   /* read mode 1: color compare */
        uint8_t m = 0xFF;                              /* bits where every cared-about plane matched */
        for (int i = 0; i < 4; i++)
            if (gc[7] & (1 << i)) m &= (uint8_t)~(latch[i] ^ ((gc[2] & (1 << i)) ? 0xFF : 0));
        *out = m;
        return 1;
    }
    *out = latch[gc[4] & 3];
    return 1;
}

/* ---- ports 3C0-3DA --------------------------------------------------------- */

/* The beam. 640x480 at 60 Hz: 525 lines of 800 dots at 25.175 MHz, the picture in
 * lines 0-479 and dots 0-639, the vertical retrace in lines 490 and 491. (The 640x400
 * text screen before it really runs at 70; nothing there looks.) */
#define LINES 525
#define VSYNC 490
static uint64_t dots(void) { return pit_now() * 25175000u / 1193182u; }

uint64_t vga_frames(void) { return (dots() / 800 + LINES - VSYNC) / LINES; }   /* retraces begun */

static uint8_t input_status(void)
{
    uint64_t d = dots();
    unsigned line = (unsigned)(d / 800 % LINES), x = (unsigned)(d % 800);
    int vs = line >= VSYNC && line < VSYNC + 2;
    return (uint8_t)((vs ? 8 : 0) | (line >= 480 || x >= 640 ? 1 : 0));
}

int vga_port_in(uint16_t port, uint8_t *v)
{
    switch (port) {
    case 0x3C0: *v = attr_i; return 1;
    case 0x3C1: *v = attr[attr_i & 0x1F]; return 1;
    case 0x3C2: *v = 0x10; return 1;
    case 0x3C4: *v = seq_i; return 1;
    case 0x3C5: *v = seq_i < 8 ? seq[seq_i] : 0; return 1;
    case 0x3C6: *v = dac_mask; return 1;
    case 0x3C7: *v = 3; return 1;
    case 0x3C8: *v = dac_wi; return 1;
    case 0x3C9: *v = dac[dac_ri][dac_rc]; if (++dac_rc == 3) { dac_rc = 0; dac_ri++; } return 1;
    case 0x3CC: *v = misc_out; return 1;
    case 0x3CE: *v = gc_i; return 1;
    case 0x3CF: *v = gc_i < 9 ? gc[gc_i] : 0; return 1;
    case 0x3D4: *v = crtc_i; return 1;
    case 0x3D5: *v = crtc_i < 0x19 ? crtc[crtc_i] : 0; return 1;
    case 0x3DA: attr_flip = 0; *v = input_status(); return 1;
    }
    return 0;
}

int vga_port_out(uint16_t port, uint8_t v)
{
    switch (port) {
    case 0x3C0:
        if (!attr_flip) attr_i = v; else attr[attr_i & 0x1F] = v;
        attr_flip ^= 1; return 1;
    case 0x3C2: misc_out = v; return 1;
    case 0x3C4: seq_i = v; return 1;
    case 0x3C5: if (seq_i < 8) seq[seq_i] = v; if (seq_i == 4) chain4 = chained(); return 1;
    case 0x3C6: dac_mask = v; return 1;
    case 0x3C7: dac_ri = v; dac_rc = 0; return 1;
    case 0x3C8: dac_wi = v; dac_wc = 0; return 1;
    case 0x3C9: dac[dac_wi][dac_wc] = v & 0x3F; if (++dac_wc == 3) { dac_wc = 0; dac_wi++; } return 1;
    case 0x3CE: gc_i = v; return 1;
    case 0x3CF: if (gc_i < 9) gc[gc_i] = v; return 1;
    case 0x3D4: crtc_i = v; return 1;
    case 0x3D5: if (crtc_i < 0x19) crtc[crtc_i] = v; return 1;
    }
    return 0;
}

/* INT 10h palette services land here too. */
void vga_dac_set(int i, uint8_t r, uint8_t g, uint8_t b) { dac[i & 255][0] = r & 63; dac[i & 255][1] = g & 63; dac[i & 255][2] = b & 63; }
void vga_attr_set(int i, uint8_t v) { attr[i & 31] = v; }
uint8_t vga_attr_get(int i) { return attr[i & 31]; }
void vga_dac_get(int i, uint8_t *r, uint8_t *g, uint8_t *b) { *r = dac[i & 255][0]; *g = dac[i & 255][1]; *b = dac[i & 255][2]; }

/* ---- scanout --------------------------------------------------------------- */

static inline uint32_t rgb(int i)
{
    i &= dac_mask;
    return 0xFF000000u | ((uint32_t)(dac[i][0] * 255 / 63) << 16)
         | ((uint32_t)(dac[i][1] * 255 / 63) << 8) | (uint32_t)(dac[i][2] * 255 / 63);
}

/* A 640x480 picture as the game drew it, a color number a pixel, and what the numbers look
 * like; 0 on the text screen. */
static int indices(uint8_t *out, uint32_t pal[256])
{
    if (mode == 3 || mode == 0x13) return 0;
    unsigned start = (unsigned)crtc[0x0C] << 8 | crtc[0x0D];
    memset(pal, 0, 256 * sizeof *pal);
    if (chain4) {
        for (int i = 0; i < 256; i++) pal[i] = rgb(i);
        unsigned row = crtc[0x13] * 8u;
        for (unsigned y = 0; y < 480; y++) for (unsigned x = 0; x < 640; x++)
            *out++ = vram[(start * 4 + y * row + x) & (sizeof vram - 1)];
        return 1;
    }
    for (int i = 0; i < 16; i++)                     /* the palette registers, then the DAC */
        pal[i] = rgb((attr[0x10] & 0x80 ? (attr[i] & 0x0F) | (attr[0x14] & 0x0F) << 4 : (attr[i] & 0x3F) | (attr[0x14] & 0x0C) << 4));
    unsigned row = crtc[0x13] * 2u;
    for (unsigned y = 0; y < 480; y++) for (unsigned x = 0; x < 80; x++) {
        const uint8_t *p = &vram[((start + y * row + x) & 0xFFFF) * 4];
        for (int b = 7; b >= 0; b--)
            *out++ = (uint8_t)((p[0] >> b & 1) | (p[1] >> b & 1) << 1 | (p[2] >> b & 1) << 2 | (p[3] >> b & 1) << 3);
    }
    return 1;
}

int vga_indices(uint8_t *out, uint32_t pal[256])
{
    int ok = indices(out, pal);
    if (ok && g_between) smooth_apply(out);
    return ok;
}

/* One pixel of it: what the text layer looks at around each letter. */
uint8_t vga_pixel(int x, int y)
{
    unsigned start = (unsigned)crtc[0x0C] << 8 | crtc[0x0D];
    if (chain4) return vram[(start * 4 + y * crtc[0x13] * 8u + x) & (sizeof vram - 1)];
    const uint8_t *p = &vram[((start + y * crtc[0x13] * 2u + x / 8) & 0xFFFF) * 4];
    int b = 7 - (x & 7);
    return (uint8_t)((p[0] >> b & 1) | (p[1] >> b & 1) << 1 | (p[2] >> b & 1) << 2 | (p[3] >> b & 1) << 3);
}

/* What the monitor shows right now, as 0xAARRGGBB: 640x480, or 640x400 of text
 * (the monitor makes that as high). */
void vga_compose(uint32_t *out, int *w, int *h)
{
    unsigned start = (unsigned)crtc[0x0C] << 8 | crtc[0x0D];
    if (mode == 3) {
        static uint32_t blink;
        const uint8_t *t = vga_text_mem();
        int cx = g_cpu.mem[0x450], cy = g_cpu.mem[0x451];
        blink++;
        *w = 640; *h = 400;
        for (int r = 0; r < 25; r++)
            for (int c = 0; c < 80; c++) {
                uint8_t ch = t[(r * 80 + c) * 2], at = t[(r * 80 + c) * 2 + 1];
                uint32_t fg = rgb(attr[at & 15] & 0x3F), bg = rgb(attr[(at >> 4) & 7] & 0x3F);
                if ((at & 0x80) && (blink & 32)) fg = bg;
                for (int y = 0; y < 16; y++) {
                    uint8_t bits = g_cpu.mem[0xBC000 + ch * 16 + y]          /* dos_boot put them there */;
                    if (r == cy && c == cx && y >= 13 && (blink & 16)) bits = 0xFF;
                    uint32_t *o = out + (r * 16 + y) * 640 + c * 8;
                    for (int x = 0; x < 8; x++) o[x] = (bits & (0x80 >> x)) ? fg : bg;
                }
            }
        return;
    }
    if (mode == 0x13) {
        *w = 320; *h = 200;
        for (unsigned i = 0; i < 320 * 200; i++) out[i] = rgb(vram[(start * 4 + i) & 0xFFFF]);
        return;
    }
    *w = 640; *h = 480;
    static uint8_t idx[640 * 480];
    uint32_t pal[256];
    vga_indices(idx, pal);
    for (int i = 0; i < 640 * 480; i++) out[i] = pal[idx[i]];
}
