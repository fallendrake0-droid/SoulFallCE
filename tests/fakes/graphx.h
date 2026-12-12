/* Host-only subset used by the real renderer. No CE headers on this path. */
#ifndef FAKE_GRAPHX_H
#define FAKE_GRAPHX_H

#include <stdint.h>

enum { GFX_LCD_WIDTH = 320, GFX_LCD_HEIGHT = 240 };
typedef enum { gfx_screen, gfx_buffer } gfx_location_t;
typedef struct { uint8_t width, height, data[]; } gfx_sprite_t;
typedef gfx_sprite_t gfx_rletsprite_t;
#define gfx_RGBTo1555(r,g,b) ((uint16_t)(((r) >> 3) << 10 | ((g) >> 3) << 5 | ((b) >> 3)))

void gfx_Begin(void);
void gfx_End(void);
void gfx_SetDrawBuffer(void);
void gfx_SetPalette(const void *colors, unsigned bytes, uint8_t offset);
void gfx_SetTransparentColor(uint8_t index);
void gfx_SetColor(uint8_t index);
void gfx_FillScreen(uint8_t index);
void gfx_SetPixel(unsigned x, unsigned y);
void gfx_HorizLine_NoClip(unsigned x, unsigned y, unsigned w);
void gfx_Line_NoClip(int x1, int y1, int x2, int y2);
void gfx_VertLine_NoClip(unsigned x, unsigned y, unsigned h);
void gfx_FillRectangle_NoClip(unsigned x, unsigned y, unsigned w, unsigned h);
void gfx_Rectangle_NoClip(unsigned x, unsigned y, unsigned w, unsigned h);
void gfx_FillCircle_NoClip(int x, int y, int r);
void gfx_GetSprite(gfx_sprite_t *sprite, int x, int y);
void gfx_Sprite_NoClip(const gfx_sprite_t *sprite, unsigned x, unsigned y);
void gfx_TransparentSprite_NoClip(const gfx_sprite_t *sprite, unsigned x, unsigned y);
void gfx_ScaledTransparentSprite_NoClip(const gfx_sprite_t *sprite, unsigned x, unsigned y,
                                       unsigned sx, unsigned sy);
void gfx_RLETSprite_NoClip(const gfx_rletsprite_t *sprite, unsigned x, unsigned y);
void gfx_SetTextScale(unsigned sx, unsigned sy);
void gfx_SetTextFGColor(uint8_t index);
void gfx_SetTextXY(int x, int y);
int gfx_GetTextX(void);
unsigned gfx_GetStringWidth(const char *s);
void gfx_PrintChar(char c);
void gfx_PrintString(const char *s);
void gfx_PrintStringXY(const char *s, int x, int y);
void gfx_PrintUInt(unsigned n, uint8_t length);
void gfx_BlitRectangle(gfx_location_t src, unsigned x, unsigned y, unsigned w, unsigned h);
void gfx_BlitLines(gfx_location_t src, unsigned y, unsigned lines);
void gfx_BlitScreen(void);
void gfx_SwapDraw(void);

/* Test probes, not part of GraphX. */
extern const uint8_t *lcd;
extern unsigned swaps, copied, filled;

#endif
