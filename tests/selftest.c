/*
 * selftest.c - the runtime's hardware models, checked without any game data,
 * so it runs anywhere. One assert per behavior the game is known to depend on.
 */
#undef NDEBUG                     /* the asserts ARE the test, in every build */
#include "machine.h"
#include <assert.h>
#include <stdarg.h>

CPU g_cpu;
Options g_opt;
uint64_t host_us(void) { return 0; }
void trace(const char *fmt, ...) { (void)fmt; }
static int ptr_x, ptr_y;
void mouse_where(int *x, int *y) { *x = ptr_x; *y = ptr_y; }
static int loudest;
void host_audio(const int16_t *s, int frames) { for (int i = 0; i < frames * 2; i++) if (abs(s[i]) > loudest) loudest = abs(s[i]); }
static uint64_t clk;
uint64_t pit_now(void) { return clk; }

static uint32_t frame[640 * 480];
static int w, h;
static void out(uint16_t port, uint8_t v) { assert(vga_port_out(port, v) || audio_port_out(port, v)); }
static uint8_t in(uint16_t port) { uint8_t v = 0; assert(vga_port_in(port, &v) || audio_port_in(port, &v)); return v; }

static void test_vga(void)
{
    vga_init();
    vga_compose(frame, &w, &h);
    assert(w == 640 && h == 400);                  /* text */

    /* mode 12h: the Map Mask picks planes, the leftmost pixel is bit 7 */
    vga_set_mode(0x12);
    out(0x3C4, 2); out(0x3C5, 4);                  /* plane 2: color 4, red */
    mem_write8(&g_cpu, 0xA000, 80, 0x80);          /* row 1, pixel 0 */
    vga_compose(frame, &w, &h);
    assert(w == 640 && h == 480 && frame[640] == 0xFFAA0000u && frame[641] == 0xFF000000u);

    /* write mode 2 with a bit mask: color 15 into one pixel, the others from the latches */
    out(0x3C5, 0x0F);
    out(0x3CE, 5); out(0x3CF, 2); out(0x3CE, 8); out(0x3CF, 0x40);
    (void)mem_read8(&g_cpu, 0xA000, 80);
    mem_write8(&g_cpu, 0xA000, 80, 15);
    vga_compose(frame, &w, &h);
    assert(frame[640] == 0xFFAA0000u && frame[641] == 0xFFFFFFFFu && frame[642] == 0xFF000000u);

    /* the planes' far end: the last pixel of the last row */
    out(0x3CF, 0xFF);
    mem_write8(&g_cpu, 0xA000, 479 * 80 + 79, 15);
    vga_compose(frame, &w, &h);
    assert(frame[640 * 480 - 1] == 0xFFFFFFFFu);

    /* VESA 101h: a byte a pixel, the window moved in 64 KB steps */
    vga_set_mode(0x101);
    vga_dac_set(9, 0, 63, 0);
    vga_set_bank(256);
    mem_write8(&g_cpu, 0xA000, 5, 9);
    vga_compose(frame, &w, &h);
    assert(frame[256 * 1024 + 5] == 0xFF00FF00u && frame[5] == 0xFF000000u);

    /* the beam: a retrace every 1/59.94 s */
    uint64_t f = vga_frames();
    clk += (uint64_t)PIT_HZ;
    assert(vga_frames() - f == 59 || vga_frames() - f == 60);
}

static void test_sound(void)
{
    audio_init();
    audio_advance(clk);                                           /* up to now, before the card starts */
    /* the Sound Blaster answers a reset with AAh and plays a block by DMA, then its interrupt */
    out(0x226, 1); out(0x226, 0);
    assert(in(0x22A) == 0xAA);
    for (int i = 0; i < 100; i++) g_cpu.mem[0x20000 + i] = i & 1 ? 255 : 0;
    out(0x0A, 5); out(0x0C, 0); out(0x0B, 0x49); out(0x02, 0); out(0x02, 0); out(0x83, 2); out(0x03, 99); out(0x03, 0); out(0x0A, 1);
    out(0x22C, 0xD1); out(0x22C, 0x40); out(0x22C, 156);          /* speaker on, 10 kHz */
    out(0x22C, 0x14); out(0x22C, 99); out(0x22C, 0);
    clk += (uint64_t)(PIT_HZ / 200); audio_advance(clk);
    assert(!sb_irq_pending() && loudest > 5000);                  /* half way */
    clk += (uint64_t)(PIT_HZ / 100); audio_advance(clk);
    assert(sb_irq_pending());
}

/* The text layer: an L of color 9 on color 3, through the string routine's stack frame. */
static void test_sharp(void)
{
    static SharpPicture p; static uint32_t big[1280 * 960];
    CPU *c = &g_cpu;
    #define PUT(off, v) mem_write16(c, c->ss, (uint16_t)(c->bp + (off)), (uint16_t)(v))
    g_opt.headless = g_opt.sharp = 1;
    vga_set_mode(0x101); vga_dac_set(9, 0, 63, 0); vga_dac_set(3, 63, 0, 0); vga_set_bank(0);
    for (int i = 0; i < 640 * 40; i++) mem_write8(c, 0xA000, (uint16_t)i, 3);
    c->ss = 0x3000; c->bp = 0x1000;
    PUT(-0x78, 'L'); PUT(-0x3A, 32); PUT(-0x60, 0); PUT(-0x5E, 0x4000); PUT(-0x50, 8); PUT(-0x48, 0); PUT(-0x28, 0); PUT(-0x2A, 9); PUT(-0x2E, 0x20);
    PUT(8, 100); PUT(6, 20);
    mem_write16(c, 0x4000, 0xA8, 0); mem_write16(c, 0x4000, 0xAA, 0x5000); mem_write16(c, 0x5000, ('L' - 32) * 2, 6);
    mem_write16(c, 0x4000, 0xA4, 0x100); mem_write16(c, 0x4000, 0xA6, 0x5000); mem_write16(c, 0x5000, 0x100 + ('L' - 32) * 2, 3);   /* its bits start at 3 */
    mem_write16(c, 0x4000, 0x38, 2); mem_write16(c, 0x4000, 0x3C, 0x200); mem_write16(c, 0x4000, 0x3E, 0x5000);
    for (int y = 0; y < 8; y++) mem_write8(c, 0x5000, (uint16_t)(0x200 + y * 2), y > 5 ? 0x1F : 0x18), mem_write8(c, 0x5000, (uint16_t)(0x201 + y * 2), y > 5 ? 0x80 : 0);
    glyph_before(c);
    for (int y = 0; y < 8; y++) for (int x = 0; x < 6; x++) if (x < 2 || y > 5) mem_write8(c, 0xA000, (uint16_t)((20 + y) * 640 + 100 + x), 9);
    glyph_after(c);
    assert(sharp_take(&p) && p.n == 1 && p.px[20 * 640 + 100] == 3);              /* the picture under it is without it */
    sharp_draw(&p, big, 1280, 960, 0);
    assert(big[45 * 1280 + 201] == 0xFF00FF00u && big[45 * 1280 + 207] == 0xFFFF0000u);
    mem_write8(c, 0xA000, 20 * 640 + 100, 7);
    assert(sharp_take(&p) && p.n == 0);                                           /* something else is there now */
    ptr_x = 100; ptr_y = 20;                                                      /* or it is the pointer */
    assert(sharp_take(&p) && p.n == 1 && p.px[20 * 640 + 100] == (0x100 | 7) && p.px[21 * 640 + 100] == 3);
    for (int i = 0; i < 640 * 40; i++) mem_write8(c, 0xA000, (uint16_t)i, 3);     /* wiped */
    ptr_x = 0; sharp_take(&p);
    assert(sharp_take(&p) && p.n == 0);
}

/* The trail's ground: copied 5 pixels on, shown 2 of them after two fifths of the time, and the picture itself left alone. */
static void test_smooth(void)
{
    static uint8_t ix[640 * 480]; uint32_t pal[256]; CPU *c = &g_cpu;
    #define STRIP(at) do { vga_set_bank(64); for (int x = 0; x < 262; x++) for (int y = 105; y < 111; y++) \
        mem_write8(c, 0xA000, (uint16_t)(y * 640 + 116 + x - 65536), (uint8_t)((x + (at)) % 200)); } while (0)
    c->sp = 0x800;
    int a[] = { 0, 110, 377, 105, 116, 0, 100 };
    for (int i = 0; i < 7; i++) mem_write16(c, c->ss, (uint16_t)(c->sp + 4 + i * 2), (uint16_t)a[i]);
    clk += (uint64_t)PIT_HZ; strip_before(c); STRIP(100); strip_after(c);
    mem_write16(c, c->ss, (uint16_t)(c->sp + 0x10), 95);
    clk += 100000; strip_before(c); STRIP(95); strip_after(c);
    clk += 45000;
    assert(vga_indices(ix, pal) && ix[105 * 640 + 116] == 95);
    g_between = 1;
    assert(vga_indices(ix, pal) && ix[105 * 640 + 116] == 98 && ix[105 * 640 + 126] == 108);
    g_between = 0;
}

int main(void)
{
    assert(cpu_alloc_mem(&g_cpu) == 0);
    test_vga();
    test_sound();
    test_sharp();
    test_smooth();
    puts("selftest: ok");
    return 0;
}

int cpu_alloc_mem(CPU *cpu) { cpu->mem = (uint8_t *)calloc(1, MEM_SIZE); return cpu->mem ? 0 : -1; }
