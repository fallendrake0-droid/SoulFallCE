#ifndef UI_H
#define UI_H

#include <graphx.h>
#include "game.h"
#include "art.h"

void rect(int x, uint8_t y, int w, uint8_t h, uint8_t color);
void frame(int x, uint8_t y, int w, uint8_t h, uint8_t color);
void star(int x, uint8_t y, uint8_t color);
void text(int x, uint8_t y, uint8_t color, const char *s);
void center(int x, uint8_t y, uint8_t color, const char *s);
void heading(uint8_t y, const char *s);
void footer(const char *s);
void option(int x, uint8_t y, int w, const char *s, bool on);
void hp_meter(int x, uint8_t y);
void draw_field(bool full);
void sync_walk(void);
void night_sky(void);
void item_option(int x, uint8_t y, uint8_t id);
void type_text(int x, uint8_t y);
void draw_battle(bool panel);
void draw_ending(void);
void draw_pause(void);
void draw_title(void);
void draw_settings(void);
void draw_credits(void);

#endif
