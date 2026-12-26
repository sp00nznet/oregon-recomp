/*
 * sharp.c - the game's letters at the window's own resolution (--sharp-text).
 *
 * The game draws as it always did, into 640x480. This only watches: of each
 * letter Genus GX draws (ot_15D68), the shape is read from the game's font, and
 * what is behind it from the screen just before. The window's picture is then the game's without the letters, scaled as usual, and
 * the letters on top, each from its own bitmap with the stairs taken out of its curves
 * (EPX three times, 8x8 for one).
 *
 * A letter is only drawn this way while the screen shows its box exactly as the
 * game left it, so nothing has to be told when text is wiped or covered. Only
 * the pointer may lie over a part, and that part shows as it is.
 */
#include "machine.h"
#include <math.h>

enum { GW = 32, GH = 32, UP = 8, SHAPES = 1024, PTR = 24 };      /* PTR: the pointer's reach, any of the game's */

typedef struct { int16_t x, y, w, h, shape; uint8_t fg, now[GW * GH], behind[GW * GH]; } Letter;
static Letter *let;
static int nlet;

typedef struct { uint8_t w, h, ink[GW * GH], *up; } Shape;      /* up: w*8 x h*8, 0 or 1 */
static Shape shape[SHAPES];
static volatile int nshape;
static unsigned seen, other, big;

/* EPX (Scale2x): a corner takes its neighbors' color where the two agree and the others don't. */
static uint8_t *epx(const uint8_t *s, int w, int h)
{
    uint8_t *d = malloc((size_t)w * h * 4);
    #define AT(x, y) ((x) < 0 || (y) < 0 || (x) >= w || (y) >= h ? 0 : s[(y) * w + (x)])
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        int p = AT(x, y), a = AT(x, y - 1), b = AT(x + 1, y), c = AT(x - 1, y), e = AT(x, y + 1);
        uint8_t *o = d + (y * 2 * w + x) * 2;
        o[0]         = (uint8_t)(c == a && c != e && a != b ? a : p);
        o[1]         = (uint8_t)(a == b && a != c && b != e ? b : p);
        o[w * 2]     = (uint8_t)(e == c && e != b && c != a ? c : p);
        o[w * 2 + 1] = (uint8_t)(b == e && b != a && e != c ? e : p);
    }
    #undef AT
    return d;
}

static int shape_of(const uint8_t *ink, int w, int h)
{
    for (int i = 0; i < nshape; i++)
        if (shape[i].w == w && shape[i].h == h && !memcmp(shape[i].ink, ink, (size_t)w * h)) return i;
    if (nshape == SHAPES) return -1;
    Shape *s = &shape[nshape];
    s->w = (uint8_t)w; s->h = (uint8_t)h; memcpy(s->ink, ink, (size_t)w * h);
    uint8_t *a = epx(ink, w, h), *b = epx(a, w * 2, h * 2);
    s->up = epx(b, w * 4, h * 4); free(a); free(b);
    return nshape++;                           /* last: the window's thread reads the ones below it */
}

static Letter cur;
static uint8_t ink[GW * GH];
static int cur_ok;

static int16_t frame16(CPU *c, int off) { return (int16_t)mem_read16(c, c->ss, (uint16_t)(c->bp + off)); }

/* bp is GX's string routine's: its x and y, and in its locals the character, the font's
 * widths, its height, the direction, the logical operation and the color. */
void glyph_before(CPU *c)
{
    cur_ok = 0;
    if ((g_opt.headless && !g_opt.sharp) || vga_mode() == 3) return;     /* in a window it can be switched on at any time */
    int ch = (uint8_t)frame16(c, -0x78);
    uint16_t fo = (uint16_t)frame16(c, -0x60), fs = (uint16_t)frame16(c, -0x5E);
    uint16_t wo = mem_read16(c, fs, (uint16_t)(fo + 0xA8)), ws = mem_read16(c, fs, (uint16_t)(fo + 0xAA));
    int w = (int16_t)mem_read16(c, ws, (uint16_t)(wo + (ch - frame16(c, -0x3A)) * 2)), h = frame16(c, -0x50);
    int x = frame16(c, 8), y = frame16(c, 6);
    if (frame16(c, -0x48) || frame16(c, -0x28)) return;                    /* turned, or not a plain copy */
    if (w > GW || h > GH) { big++; return; }
    if (w <= 0 || h <= 0 || x < 0 || y < 0 || x + w > 640 || y + h > 480) return;
    cur.x = (int16_t)x; cur.y = (int16_t)y; cur.w = (int16_t)w; cur.h = (int16_t)h; cur.fg = (uint8_t)frame16(c, -0x2A);
    for (int i = 0; i < w * h; i++) cur.behind[i] = vga_pixel(x + i % w, y + i / w);
    int solid = !(frame16(c, -0x2E) & 0x20), bg = (uint8_t)frame16(c, -0x2C);                    /* it draws its own background */
    /* its bits: the font's strike is an image at +24h, a row of bytes +14h long, the letters side by side */
    int at = mem_read16(c, mem_read16(c, fs, (uint16_t)(fo + 0xA6)), (uint16_t)(mem_read16(c, fs, (uint16_t)(fo + 0xA4)) + (ch - frame16(c, -0x3A)) * 2));
    int row = mem_read16(c, fs, (uint16_t)(fo + 0x24 + 0x14));
    uint16_t io = mem_read16(c, fs, (uint16_t)(fo + 0x24 + 0x18)), is = mem_read16(c, fs, (uint16_t)(fo + 0x24 + 0x1A));
    for (int i = 0; i < w * h; i++) {
        int b = at + i % w;
        ink[i] = c->mem[(is * 16u + io + (unsigned)(i / w * row + b / 8)) & 0xFFFFF] >> (7 - b % 8) & 1;
        if (solid) cur.behind[i] = (uint8_t)bg;
    }
    cur_ok = 1;
}

void glyph_after(CPU *c)
{
    (void)c;
    if (!cur_ok) return;
    int w = cur.w, h = cur.h, n = 0;
    for (int i = 0; i < w * h; i++) {
        cur.now[i] = vga_pixel(cur.x + i % w, cur.y + i / w);
        if (!ink[i]) continue;
        n++;
        if (cur.now[i] != cur.fg) { other++; return; }     /* cut off, or drawn elsewhere than on the screen */
    }
    if (!let) let = malloc(SHARP_MAX * sizeof *let);
    int k = 0;                                 /* what was in its place is gone */
    for (int i = 0; i < nlet; i++) {
        Letter *l = &let[i];
        if (l->x < cur.x + w && cur.x < l->x + l->w && l->y < cur.y + h && cur.y < l->y + l->h) continue;
        if (k != i) let[k] = *l;
        k++;
    }
    nlet = k;
    if (!n || n == w * h) return;              /* a space */
    /* Behind the ink: what was there, unless that was ink too (text over the same text); then the nearest that isn't. */
    for (int i = 0; i < w * h; i++) {
        if (!ink[i] || cur.behind[i] != cur.fg) continue;
        for (int d = 1, got = 0; d < w + h && !got; d++)
            for (int s = 0; s < 4 && !got; s++) {
                int xx = i % w + (s == 0 ? -d : s == 1 ? d : 0), yy = i / w + (s == 2 ? -d : s == 3 ? d : 0);
                if (xx < 0 || yy < 0 || xx >= w || yy >= h || ink[yy * w + xx]) continue;
                cur.behind[i] = cur.behind[yy * w + xx]; got = 1;
            }
    }
    cur.shape = (int16_t)shape_of(ink, w, h);
    if (cur.shape < 0) return;
    if (nlet == SHARP_MAX) memmove(let, let + 1, --nlet * sizeof *let);
    let[nlet++] = cur; seen++;
}

int sharp_take(SharpPicture *p)
{
    static uint8_t idx[640 * 480];
    if (!vga_indices(idx, p->pal)) return 0;
    for (int i = 0; i < 640 * 480; i++) p->px[i] = idx[i];
    static int was_x, was_y;                   /* the pointer is drawn a moment after it moved */
    int mx, my;
    mouse_where(&mx, &my);
    p->n = 0;
    for (int i = 0; i < nlet; i++) {
        Letter *l = &let[i];
        const Shape *s = &shape[l->shape];
        int inked = 0, n = 0, gone = 0;
        for (int k = 0; k < l->w * l->h && !gone; k++) {
            int x = l->x + k % l->w, y = l->y + k / l->w, same = idx[y * 640 + x] == l->now[k];
            gone = !same && !((abs(x - mx) < PTR && abs(y - my) < PTR) || (abs(x - was_x) < PTR && abs(y - was_y) < PTR));
            n += s->ink[k]; inked += same && s->ink[k];
        }
        if (gone || inked * 2 < n) continue;
        for (int k = 0; k < l->w * l->h; k++) {
            int at = (l->y + k / l->w) * 640 + l->x + k % l->w;
            if (idx[at] != l->now[k]) p->px[at] |= 0x100;
            else if (s->ink[k]) p->px[at] = l->behind[k];
        }
        p->g[p->n++] = (SharpGlyph){ l->x, l->y, l->shape, l->fg };
    }
    was_x = mx; was_y = my;
    return 1;
}

static inline uint32_t mix(uint32_t a, uint32_t b, unsigned f)      /* f of 256 */
{
    uint32_t rb = ((a & 0xFF00FF) * (256 - f) + (b & 0xFF00FF) * f) >> 8 & 0xFF00FF;
    uint32_t g = ((a & 0x00FF00) * (256 - f) + (b & 0x00FF00) * f) >> 8 & 0x00FF00;
    return 0xFF000000u | rb | g;
}

/* Where output pixel i of n looks in a row of `src`: a pixel, and how much of the next. */
static void at(int i, int n, int src, int smooth, int *px, unsigned *f)
{
    double k = (double)n / src, u = (i + 0.5) / k;
    if (!smooth || k <= 1) { *px = (int)u; *f = 0; return; }
    u -= 0.5; if (u < 0) u = 0;
    int b = (int)u; double t = u - b;
    if (smooth == 1) t = (t - 0.5) * k + 0.5;
    *px = b; *f = (unsigned)(t <= 0 ? 0 : t >= 1 ? 256 : t * 256);
    if (b >= src - 1) { *px = src - 1; *f = 0; }
}

void sharp_draw(const SharpPicture *p, uint32_t *out, int w, int h, int smooth)
{
    uint32_t *row[2] = { malloc((size_t)w * 4), malloc((size_t)w * 4) };
    int has[2] = { -1, -1 }, *xi = malloc((size_t)w * sizeof *xi);
    unsigned *xf = malloc((size_t)w * sizeof *xf);
    for (int x = 0; x < w; x++) at(x, w, 640, smooth, &xi[x], &xf[x]);
    for (int y = 0; y < h; y++) {
        int sy; unsigned f;
        at(y, h, 480, smooth, &sy, &f);
        uint32_t *r[2];
        for (int k = 0; k < 2; k++) {
            int n = sy + k > 479 ? 479 : sy + k;
            if (k && !f) { r[1] = r[0]; break; }
            if (has[n & 1] != n) {
                const uint16_t *s = p->px + n * 640;
                has[n & 1] = n;
                for (int x = 0; x < w; x++) {
                    uint32_t c = p->pal[s[xi[x]] & 0xFF];
                    row[n & 1][x] = xf[x] ? mix(c, p->pal[s[xi[x] + 1] & 0xFF], xf[x]) : c;
                }
            }
            r[k] = row[n & 1];
        }
        if (!f) memcpy(out + (size_t)y * w, r[0], (size_t)w * 4);
        else for (int x = 0; x < w; x++) out[(size_t)y * w + x] = mix(r[0][x], r[1][x], f);
    }
    free(row[0]); free(row[1]); free(xi); free(xf);

    double kx = w / 640.0, ky = h / 480.0;
    for (int i = 0; i < p->n; i++) {
        const SharpGlyph *g = &p->g[i];
        const Shape *s = &shape[g->shape];
        int x1 = (int)((g->x + s->w) * kx + 0.999), y1 = (int)((g->y + s->h) * ky + 0.999);
        for (int y = (int)(g->y * ky); y < y1 && y < h; y++) for (int x = (int)(g->x * kx); x < x1 && x < w; x++) {
            if (p->px[(int)((y + 0.5) / ky) * 640 + (int)((x + 0.5) / kx)] & 0x100) continue;
            int in = 0;                                                    /* 16 samples of the 8x8-times shape */
            for (int k = 0; k < 16; k++) {
                int mx = (int)floor(((x + (k % 4 + 0.5) / 4) / kx - g->x) * UP), my = (int)floor(((y + (k / 4 + 0.5) / 4) / ky - g->y) * UP);
                if (mx >= 0 && my >= 0 && mx < s->w * UP && my < s->h * UP) in += s->up[my * s->w * UP + mx];
            }
            if (in) out[(size_t)y * w + x] = mix(out[(size_t)y * w + x], p->pal[g->fg], (unsigned)in * 16);
        }
    }
}

void sharp_note(char *t, int n) { snprintf(t, n, "%u letters, %d shapes, %u cut or not on the screen, %u too big", seen, (int)nshape, other, big); }
