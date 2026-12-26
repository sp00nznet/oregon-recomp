/*
 * selftest.c - the runtime's hardware models, checked without any game data,
 * so it runs anywhere. One assert per behaviour the game is known to depend on.
 */
#undef NDEBUG                     /* the asserts ARE the test, in every build */
#include "machine.h"
#include <assert.h>
#include <stdarg.h>

CPU g_cpu;
Options g_opt;
uint64_t host_us(void) { return 0; }
void trace(const char *fmt, ...) { (void)fmt; }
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
    out(0x3C4, 2); out(0x3C5, 4);                  /* plane 2: colour 4, red */
    mem_write8(&g_cpu, 0xA000, 80, 0x80);          /* row 1, pixel 0 */
    vga_compose(frame, &w, &h);
    assert(w == 640 && h == 480 && frame[640] == 0xFFAA0000u && frame[641] == 0xFF000000u);

    /* write mode 2 with a bit mask: colour 15 into one pixel, the others from the latches */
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

int main(void)
{
    assert(cpu_alloc_mem(&g_cpu) == 0);
    test_vga();
    test_sound();
    puts("selftest: ok");
    return 0;
}

int cpu_alloc_mem(CPU *cpu) { cpu->mem = (uint8_t *)calloc(1, MEM_SIZE); return cpu->mem ? 0 : -1; }
