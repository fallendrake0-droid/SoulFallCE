#ifndef UI_H
#define UI_H

#include <graphx.h>
#include "game.h"
#include "art.h"

/* The draw page's last menu values. In text scenes the same bytes
   hold a text pen instead. A cold paint never depends on history. */
typedef struct { const char *hint; uint8_t row, hp; } Menu;

void rect(int x, uint8_t y, int w, uint8_t h, uint8_t color);
void border(int x, uint8_t y, int w, uint8_t h, uint8_t rim, uint8_t color);
void frame(int x, uint8_t y, int w, uint8_t h, uint8_t color);
void star(int x, uint8_t y, uint8_t color);
void text(int x, uint8_t y, uint8_t color, const char *s);
void center(int x, uint8_t y, uint8_t color, const char *s);
void heading(uint8_t y, const char *s);
void footer(const char *s);
bool dirty_row(uint8_t i);
/* True when the row was painted and needs its variable suffix too. */
bool option(int x, uint8_t y, int w, const char *s, uint8_t row);
void hp_meter(int x, uint8_t y);
/* The return value says whether the field prompt was repainted. */
bool draw_field(bool full);
void sync_walk(bool changed);
bool stable_field(void);
void night_sky(void);
void lower_sky(void);
void item_option(int x, uint8_t y, uint8_t id);
void type_text(int x, uint8_t y);
void draw_battle(uint8_t prior, uint8_t page);
void draw_ending(void);
void draw_pause(Menu *old);
void draw_atlas(Menu *old);
void draw_title(Menu *old);
void draw_gallery(void);
void draw_journal(void);
void draw_settings(void);
void draw_credits(void);

#endif
