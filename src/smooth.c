/*
 * smooth.c - the trail's ground between the game's steps (--smooth).
 *
 * While the wagon rolls, the game copies the strip of ground at the foot of the
 * trail view (ot_0A52E, always to 116,105-377,110) 5 pixels further every 75 to 175 ms. This keeps
 * the strip from before and after each copy, and the window shows the whole
 * pixels in between as time goes by, one step behind. The game's memory is
 * not touched, and nothing in it depends on where the strip is.
 *
 * The rest has nothing in between to show: the mountains move 1 pixel at a time, and the
 * wagon is four drawings in one place. The hunt is left alone on purpose: a shot is tested
 * against the pixels of the animal where the game has it, so one drawn elsewhere would lie.
 */
#include "machine.h"

enum { X = 116, Y = 105, W = 262, H = 6 };
int g_between;                                 /* on while the window's picture is made */
static uint8_t was[W * H], now[W * H];
static int from = -1, to, ours;                /* where in its picture the strip was cut */
static uint64_t t0, took;

static void look(uint8_t *p) { for (int i = 0; i < W * H; i++) p[i] = vga_pixel(X + i % W, Y + i / W); }

void strip_before(CPU *c)
{
    #define ARG(n) (int16_t)mem_read16(c, c->ss, (uint16_t)(c->sp + (n)))
    ours = ARG(0xC) == X && ARG(0xA) == Y && ARG(8) == X + W - 1 && ARG(6) == Y + H - 1 && !ARG(4) && vga_mode() != 3;
    if (!ours) return;
    from = to; to = ARG(0x10);
    look(was);
}

void strip_after(CPU *c)
{
    (void)c;
    if (!ours) return;
    look(now);
    uint64_t t = pit_now();
    took = t - t0; t0 = t;
    if (took > PIT_HZ / 4) took = (uint64_t)(PIT_HZ * 0.175);       /* it had stood still */
}

/* The picture, a color number a pixel, on its way to the window. */
void smooth_apply(uint8_t *idx)
{
    int step = from - to;
    uint64_t t = pit_now() - t0;
    if (step <= 1 || step > 16 || !took || t >= took) return;
    int d = (int)(t * (unsigned)step / took);                       /* so far of the step's pixels */
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        uint8_t *p = &idx[(Y + y) * 640 + X + x];
        if (*p != now[y * W + x]) continue;                         /* the pointer, or another screen by now */
        *p = x >= d ? was[y * W + x - d] : now[y * W + x + step - d];
    }
}
