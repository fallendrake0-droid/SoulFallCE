#include "ui.h"

_Static_assert(sizeof(gfx_sprite_t) == 2, "GraphX sprite header must be two bytes");
_Static_assert(sizeof(Battle) <= sizeof game.walking_patch, "Review the shared RAM budget");

static uint8_t old_x, old_y, prompt;
static bool new_prompt;

typedef struct { uint8_t floor, seam, detail, edge; } Theme;
static const Theme themes[] = {
    {SAND, BARK, SUN, SEA}, {DENIM, BLUE, HAZE, DEEP},
    {BARK, WINE, SAND, DEEP}, {LEAF, PINE, BUD, PINE},
    {BLUE, NIGHT, DENIM, DEEP}, {HAZE, DENIM, LILAC, BLUE},
    {PLUM, NIGHT, DUSK, WINE}
};

static void ground(const Theme *t) {
    gfx_FillScreen(t->edge);
    /* Broken wavelets beyond the rim. */
    uint8_t wave = 27;
    for (uint8_t i = 0; i < 32; ++i) {
        int x = (i & 1 ? 292 : 3) + (i * 7 & 15);
        rect(x, wave, 5 + (i & 7), 1, i & 2 ? SURF : DENIM);
        wave += 19;
        if (wave >= 27 + 178) wave -= 178;
    }
    rect(28, 37, 264, 171, INK);
    rect(30, 38, 260, 166, t->seam);
    rect(32, 40, 256, 160, t->floor);
    rect(32, 39, 256, 1, t->detail);
    if (game.p.room == QUAY || game.p.room == STAIR) {
        for (uint8_t y = 55; y < 200; y += 16) {
            rect(32, y, 256, 1, t->seam);
            rect(32, y + 1, 256, 1, t->detail);
            for (int x = 48 + (y & 16); x < 288; x += 64) rect(x, y - 15, 1, 15, t->seam);
        }
    }
    int x = 35;
    uint8_t y = 44;
    for (uint8_t i = 0; i < 60; ++i) {
        rect(x, y, 4, 1, i & 1 ? t->detail : t->seam);
        if (!(i & 3)) rect(x + 5, y - 2, 2, 2, t->detail);
        x += 67;
        if (x >= 35 + 245) x -= 245;
        y += 37;
        if (y >= 44 + 151) y -= 151;
    }
}

static void door(uint8_t dir) {
    int x = dir == WEST ? 16 : dir == EAST ? 288 : 152;
    uint8_t y = dir == NORTH ? 24 : dir == SOUTH ? 200 : 112;
    uint8_t color = locked(dir) ? PEACH : MINT;
    if (dir <= EAST) {
        rect(x, y - 8, 16, 32, INK);
        rect(x, y - 8, 16, 2, color);
        rect(x, y + 22, 16, 2, color);
    } else {
        rect(x - 8, y, 32, 16, INK);
        rect(x - 8, y, 2, 16, color);
        rect(x + 22, y, 2, 16, color);
    }
    if (color == PEACH) {
        frame(x + 5, y + 3, 6, 6, color);
        rect(x + 3, y + 7, 10, 6, color);
        rect(x + 7, y + 8, 2, 3, WINE);
    } else {
        for (uint8_t i = 0; i < 5; ++i) {
            uint8_t d = dir & 1 ? 10 - i : 4 + i;
            if (dir <= EAST) rect(x + d, y + 8 - i, 2, 1 + i * 2, color);
            else rect(x + 8 - i, y + d, 1 + i * 2, 2, color);
        }
    }
}

static void feature(const Stamp *s, uint8_t keeper) {
    static const uint8_t art[] = {
        0, STONE, FIR, GEM, 0, HOME, LAMP, SIGN, MOTH, MAIL, WELL, BOX,
        CHIME, CHIME, CHIME, 0, CHIME
    };
    uint8_t kind = s->kind, id = art[kind];
    int x = TILE_X(s) + 32, w = TILE_W(s);
    uint8_t y = TILE_Y(s) + 40, h = TILE_H(s);
    if (kind == WATER) {
        rect(x, y, w, h, NIGHT);
        rect(x + 1, y + 3, w - 2, h - 4, SEA);
        rect(x + 1, y + h - 2, w - 2, 2, SURF);
        for (uint8_t i = 6; i < h; i += 10) {
            rect(x + ((i & 4) ? 2 : w - 11), y + i, 8, 1, MINT);
        }
    } else if (kind == HOUSE) {
        sprite(id, x, y - 3, 2);
    } else if (kind < BOARD) {
        for (uint8_t j = 0; j < h; j += 16) {
            for (int i = 0; i < w; i += 16) sprite(id, x + i, y + j, 1);
        }
    } else {
        uint8_t shine = SUN;
        if (kind == KEEPER) {
            id = CRAB + keeper;
            shine = PEACH;
            if (game.p.cleared & BIT(keeper)) {
                shine = MINT;
                if (!(game.p.spared & BIT(keeper))) {
                    sprite(STONE, x, y, 1);
                    return;
                }
            }
        }
        rect(x + 2, y + 13, 12, 3, INK);
        sprite(id, x, y - 2, 1);
        if (kind == CACHE && (game.p.caches & BIT(game.p.room))) {
            rect(x, y + 1, 16, 6, NIGHT);
            rect(x + 2, y + 2, 12, 1, BARK);
        } else if (kind >= RAIN && kind <= FLOWER) {
            uint8_t c = game.p.tune > kind - RAIN ? MINT : IVORY;
            rect(x + 2, y + 3, 12, 9, INK);
            text(x + 4, y + 4, c, kind == RAIN ? "R" : kind == BUDDING ? "B" : "F");
        } else {
            star(x + 8, y - 6, shine);
        }
    }
}

void hp_meter(int x, uint8_t y) {
    uint8_t hp = game.p.hp, cap = max_hp(&game.p);
    text(x, y, IVORY, "HP");
    rect(x + 21, y + 1, 60, 6, WINE);
    if (hp) rect(x + 21, y + 1, hp * 60 / cap, 6, hp <= 6 ? PEACH : MINT);
    gfx_SetTextXY(x + 87, y);
    gfx_PrintUInt(hp, 2);
    gfx_PrintChar('/');
    gfx_PrintUInt(cap, 2);
}

static void field_footer(uint8_t tile) {
    rect(0, 217, 320, 23, INK);
    rect(0, 217, 320, 1, DENIM);
    text(10, 225, tile ? SUN : IVORY, tile ? "2nd: " : "To do: ");
    gfx_PrintString(tile ? target_name(tile) : objective());
    text(217, 225, LILAC, "CLEAR: pause");
}

static void draw_world(void) {
    const Room *room = &rooms[game.p.room];
    ground(&themes[game.p.room]);
    for (const Stamp *s = room->map; s->kind; ++s) feature(s, room->keeper);
    for (uint8_t d = 0; d < 4; ++d) if (room->exit[d] != SEALED) door(d);
    rect(0, 0, 320, 23, INK);
    star(12, 11, GOLD);
    text(22, 8, IVORY, room->name);
    for (uint8_t i = 0; i < KEEPERS; ++i) {
        uint8_t color = DENIM;
        if (game.p.cleared & BIT(i)) color = game.p.spared & BIT(i) ? MINT : PEACH;
        rect(132 + i * 9, 9, 5, 5, color);
    }
    hp_meter(184, 8);
}

void draw_field(bool full) {
    gfx_sprite_t *underfoot = (gfx_sprite_t *)game.walking_patch;
    if (full) {
        draw_world();
        game.walking_patch[0] = PATCH_W;
        game.walking_patch[1] = PATCH_H;
    } else {
        gfx_Sprite_NoClip(underfoot, old_x + 24, old_y + 27);
    }
    old_x = game.p.x;
    old_y = game.p.y;
    uint8_t next = nearby();
    new_prompt = full || next != prompt;
    if (new_prompt) field_footer(prompt = next);
    int x = old_x + 24;
    uint8_t y = old_y + 27;
    gfx_GetSprite(underfoot, x, y);
    rect(x + 2, y + 15, 12, 3, INK);
    sprite(HERO, x, y + (((old_x + old_y) >> 3) & 1), 1);
}

/* Both display pages start identical. After a swap only the union of the
   old and new walker bounds (a 2 px step), and any new prompt, need syncing. */
void sync_walk(void) {
    gfx_BlitRectangle(gfx_screen, old_x + 22, old_y + 25, PATCH_W + 4, PATCH_H + 4);
    if (new_prompt) gfx_BlitLines(gfx_screen, 217, 23);
}
