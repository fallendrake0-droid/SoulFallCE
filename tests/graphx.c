/* Two software pages for renderer regressions. This checks damage tracking,
   draw order and NoClip bounds, not the CE rasterizer or LCD timing. */
#include <assert.h>
#include <string.h>
#include <graphx.h>
#include "art.h"

enum { W = GFX_LCD_WIDTH, H = GFX_LCD_HEIGHT };
static uint8_t pages[2][W * H];
static uint8_t *draw, color, fg;
static unsigned front, scale;
static int tx, ty;
const uint8_t *lcd;
unsigned swaps, copied, filled;

void gfx_Begin(void) {
    assert(!lcd);
    memset(pages, 0, sizeof pages);
    front = 0;
    lcd = pages[front];
    scale = 1;
}

void gfx_SetDrawBuffer(void) { draw = pages[front ^ 1]; }

void gfx_End(void) {
    assert(lcd && draw != lcd);
    draw = NULL;
    lcd = NULL;
}

void gfx_SwapDraw(void) {
    assert(draw && draw != lcd);
    front ^= 1;
    lcd = draw;
    gfx_SetDrawBuffer();
    ++swaps;
}

void gfx_SetPalette(const void *colors, unsigned bytes, uint8_t offset) {
    assert(colors && offset == INK && bytes == 2 * (SAND - INK + 1));
    /* FNV-1a of 3.1's actual A..Z palette, low bytes first. */
    const uint16_t *words = colors;
    uint32_t hash = 2166136261u;
    for (unsigned i = 0; i < bytes / 2; ++i) {
        hash = (hash ^ (words[i] & 255)) * 16777619u;
        hash = (hash ^ (words[i] >> 8)) * 16777619u;
    }
    assert(hash == 0xe5b04316u);
}

static void bounds(unsigned x, unsigned y, unsigned w, unsigned h) {
    assert(draw && draw != lcd && x < W && y < H && w && h && w <= W - x && h <= H - y);
}

void gfx_BlitRectangle(gfx_location_t src, unsigned x, unsigned y, unsigned w, unsigned h) {
    bounds(x, y, w, h);
    copied += w * h;
    unsigned from = front ^ src;
    for (unsigned i = y * W + x; h; --h, i += W)
        memcpy(pages[from ^ 1] + i, pages[from] + i, w);
}

void gfx_BlitLines(gfx_location_t src, unsigned y, unsigned lines) {
    gfx_BlitRectangle(src, 0, y, W, lines);
}
void gfx_BlitScreen(void) { gfx_BlitLines(gfx_screen, 0, H); }

static void paint(unsigned x, unsigned y, unsigned w, unsigned h, uint8_t index) {
    bounds(x, y, w, h);
    assert(index >= INK && index <= SAND);
    for (unsigned i = y * W + x; h; --h, i += W) memset(draw + i, index, w);
}

void gfx_SetTransparentColor(uint8_t index) { assert(index == '.'); }
void gfx_SetColor(uint8_t index) { color = index; }
void gfx_FillScreen(uint8_t index) { paint(0, 0, W, H, index); filled += W * H; }
void gfx_SetPixel(unsigned x, unsigned y) { paint(x, y, 1, 1, color); }
void gfx_HorizLine_NoClip(unsigned x, unsigned y, unsigned w) { paint(x, y, w, 1, color); }
/* Straight lines for the world map's connections. Clipped to the LCD;
   like the other line helpers it does not touch the filled counter. */
void gfx_Line_NoClip(int x1, int y1, int x2, int y2) {
    assert(color >= INK && color <= SAND);
    int dx = x2 > x1 ? x2 - x1 : x1 - x2, sx = x1 < x2 ? 1 : -1;
    int dy = y2 > y1 ? y1 - y2 : y2 - y1, sy = y1 < y2 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        if (x1 >= 0 && x1 < W && y1 >= 0 && y1 < H)
            draw[(unsigned)y1 * W + (unsigned)x1] = color;
        if (x1 == x2 && y1 == y2) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x1 += sx; }
        if (e2 <= dx) { err += dx; y1 += sy; }
    }
}

void gfx_VertLine_NoClip(unsigned x, unsigned y, unsigned h) { paint(x, y, 1, h, color); }

void gfx_FillRectangle_NoClip(unsigned x, unsigned y, unsigned w, unsigned h) {
    paint(x, y, w, h, color);
    filled += w * h;
}

void gfx_Rectangle_NoClip(unsigned x, unsigned y, unsigned w, unsigned h) {
    gfx_HorizLine_NoClip(x, y, w);
    gfx_HorizLine_NoClip(x, y + h - 1, w);
    gfx_VertLine_NoClip(x, y, h);
    gfx_VertLine_NoClip(x + w - 1, y, h);
}

void gfx_FillCircle_NoClip(int x, int y, int r) {
    bounds(x - r, y - r, 2 * r + 1, 2 * r + 1);
    for (int j = -r; j <= r; ++j)
        for (int i = -r; i <= r; ++i)
            if (i*i + j*j <= r*r) gfx_SetPixel(x + i, y + j);
}

void gfx_GetSprite(gfx_sprite_t *s, int x, int y) {
    bounds(x, y, s->width, s->height);
    for (unsigned j = 0; j < s->height; ++j)
        memcpy(s->data + j * s->width, draw + (y + j) * W + x, s->width);
}

void gfx_Sprite_NoClip(const gfx_sprite_t *s, unsigned x, unsigned y) {
    bounds(x, y, s->width, s->height);
    for (unsigned j = 0; j < s->height; ++j)
        memcpy(draw + (y + j) * W + x, s->data + j * s->width, s->width);
}

void gfx_ScaledTransparentSprite_NoClip(const gfx_sprite_t *s, unsigned x, unsigned y,
                                       unsigned sx, unsigned sy) {
    bounds(x, y, s->width * sx, s->height * sy);
    const uint8_t *p = s->data;
    for (unsigned j = 0; j < s->height; ++j)
        for (unsigned i = 0; i < s->width; ++i, ++p)
            if (*p != '.') paint(x + i * sx, y + j * sy, sx, sy, *p);
}

void gfx_TransparentSprite_NoClip(const gfx_sprite_t *s, unsigned x, unsigned y) {
    gfx_ScaledTransparentSprite_NoClip(s, x, y, 1, 1);
}

void gfx_RLETSprite_NoClip(const gfx_rletsprite_t *s, unsigned x, unsigned y) {
    bounds(x, y, s->width, s->height);
    const uint8_t *p = s->data;
    for (unsigned j = 0; j < s->height; ++j) {
        unsigned i = 0;
        while (i < s->width) {
            i += *p++;
            assert(i <= s->width);
            if (i == s->width) break;
            unsigned n = *p++;
            assert(n && n <= s->width - i);
            while (n--) paint(x + i++, y + j, 1, 1, *p++);
        }
    }
    assert(!*p); /* All RLET data in this game are string literals. */
}

/* Default proportional advances for printable ASCII. Sparse stand-in
   glyphs expose stale pixels without embedding GraphX's bitmap font. */
static unsigned advance(char c) {
    static const uint8_t widths[] = {
        3,4,6,8,8,8,8,5,5,5,8,7,4,7,3,8, 8,7,8,8,8,8,8,8,8,8,3,4,6,7,6,7,
        8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8, 8,8,8,8,8,8,8,8,8,8,8,5,8,5,8,8,
        4,8,8,8,8,8,8,8,8,5,8,8,5,8,8,8, 8,8,8,8,7,8,8,8,8,8,8,7,3,7,8,8
    };
    assert(c >= ' ' && c <= '~');
    return widths[c - ' '] * scale;
}

void gfx_SetTextScale(unsigned sx, unsigned sy) { assert(sx == sy && sx); scale = sx; }
void gfx_SetTextFGColor(uint8_t index) { fg = index; }
void gfx_SetTextXY(int x, int y) { tx = x; ty = y; }
int gfx_GetTextX(void) { return tx; }
unsigned gfx_GetStringWidth(const char *s) {
    unsigned w = 0;
    while (*s) w += advance(*s++);
    return w;
}

void gfx_PrintChar(char c) {
    unsigned w = advance(c);
    bounds(tx, ty, 8 * scale, 8 * scale);
    if (c != ' ') {
        for (unsigned j = 0; j < 7; ++j)
            if (c & (1 << j)) paint(tx, ty + j * scale, w - scale, scale, fg);
    }
    tx += w;
}

void gfx_PrintString(const char *s) { while (*s) gfx_PrintChar(*s++); }
void gfx_PrintStringXY(const char *s, int x, int y) { gfx_SetTextXY(x, y); gfx_PrintString(s); }
void gfx_PrintUInt(unsigned n, uint8_t length) {
    char digits[10];
    unsigned i = 0;
    do {
        assert(i < sizeof digits);
        digits[i++] = '0' + n % 10;
        n /= 10;
    } while (n || i < length);
    while (i) gfx_PrintChar(digits[--i]);
}
