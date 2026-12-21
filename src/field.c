#include "ui.h"

_Static_assert(sizeof(gfx_sprite_t) == 2, "GraphX sprite header must be two bytes");
/* The five original keeper portraits stay contiguous (CRAB..DRAGON ==
   VESPER + 1 ids); Morrow's portrait is appended at the end of the art
   enum and reached only through keeper_sprite(). */
_Static_assert(DRAGON - CRAB + 1 == VESPER + 1, "Five contiguous keeper portraits");
_Static_assert(sizeof(Battle) + sizeof game.trail <= sizeof game.walking_patch, "Review the shared RAM budget");

static uint8_t old_x, old_y, prompt;

typedef struct { uint8_t floor, seam, detail, edge; } Theme;
static const Theme themes[] = {
    {SAND, BARK, SUN, SEA}, {DENIM, BLUE, HAZE, DEEP},
    {BARK, WINE, SAND, DEEP}, {LEAF, PINE, BUD, PINE},
    {BLUE, NIGHT, DENIM, DEEP}, {HAZE, DENIM, LILAC, BLUE},
    {PLUM, NIGHT, DUSK, WINE},
    /* Glass Shoal: pale glass floor, lilac seams, sun glints, deep
       water edge — distinct from the seven existing rooms. */
    {FOAM, LILAC, SUN, DEEP}
};
_Static_assert(sizeof themes / sizeof themes[0] == ROOM_COUNT, "One theme per room");

static void ground(const Theme *t) {
    /* Fill only the walkable floor (x28..291, y37..207) instead of the
       whole 320x240 screen. The rim strips below tile the edges, the HUD
       band paints y0..22 and the footer y217..239 on this same full
       frame, so a full-screen fill was writing about 31.6k pixels that
       the frame, HUD and footer immediately covered again. Coverage
       stays complete - floor rectangle, four rim strips, HUD and footer
       together tile every screen pixel exactly once - and compare()'s
       zero-byte guard fails the instant any gap appears. */
    rect(28, 37, 264, 171, t->floor);
    /* Cover the exposed strips, not three nested solid fields. The HUD
       and footer will overwrite 0..22 and 217..239 respectively. */
    rect(0, 23, 320, 14, t->edge);
    rect(0, 37, 28, 171, t->edge);
    rect(292, 37, 28, 171, t->edge);
    rect(0, 208, 320, 9, t->edge);
    /* Broken wavelets beyond the rim. */
    uint8_t wave = 27, dx = 0;
    for (uint8_t i = 0; i < 32; ++i) {
        unsigned x = (i & 1 ? 292u : 3u) + dx;
        gfx_SetColor(i & 2 ? SURF : DENIM);
        gfx_HorizLine_NoClip(x, wave, (uint8_t)(5 + (i & 7)));
        dx = (dx + 7) & 15;
        wave += 19;
        if (wave >= 27 + 178) wave -= 178;
    }
    frame(28, 37, 264, 171, INK);
    frame(29, 37, 262, 170, INK);
    rect(30, 204, 260, 3, INK);
    frame(30, 38, 260, 166, t->seam);
    frame(31, 38, 258, 165, t->seam);
    rect(32, 200, 256, 3, t->seam);
    rect(32, 39, 256, 1, t->detail);
    if (game.p.room == QUAY || game.p.room == STAIR) {
        for (uint8_t y = 55; y < 200; y += 16) {
            gfx_SetColor(t->detail);
            gfx_HorizLine_NoClip(32, y + 1, 256);
            gfx_SetColor(t->seam);
            gfx_HorizLine_NoClip(32, y, 256);
            for (unsigned x = 48 + (y & 16); x < 288; x += 64) gfx_VertLine_NoClip(x, y - 15, 15);
        }
    }
    unsigned x = 35;
    uint8_t y = 44;
    uint8_t detail = t->detail, seam = t->seam;
    for (uint8_t i = 60; i; --i) {
        gfx_SetColor(i & 1 ? detail : seam);
        gfx_HorizLine_NoClip(x, y, 4);
        if (!(i & 3)) rect((int)x + 5, y - 2, 2, 2, detail);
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
        CHIME, CHIME, CHIME, 0, 0, CHIME
    };
    _Static_assert(sizeof art == BELL + 1,
                   "The art table covers exactly EMPTY..BELL");
    uint8_t kind = s->kind;
    int x = TILE_X(s) + 32, w = TILE_W(s);
    uint8_t y = TILE_Y(s) + 40, h = TILE_H(s);
    /* Phase 13: the three Glass Song stations are drawn from
       primitives and branch BEFORE the art table, which ends at BELL.
       Their light state derives only from the transient sequence
       counter and the permanent resonance bit — never from a second
       copy of the drawing state. Dormant: outline, fill, one glint.
       Partially lit: a sun star. Sung: gold outline and a mint star. */
    if (kind >= POOL_KEEL && kind <= SHORE_DAWN) {
        uint8_t lit;
        if (game.p.progress & SHOAL_RESONANCE) lit = 2;
        else if (kind == POOL_KEEL) lit = game.shoal_step >= 1 ? 1 : 0;
        else if (kind == POOL_LANTERN) lit = game.shoal_step >= 2 ? 1 : 0;
        else lit = 0; /* Dawn Shore brightens only when the song is sung */
        if (kind == SHORE_DAWN) {
            frame(x, y, w, h, lit == 2 ? GOLD : LILAC);
            rect(x + 1, y + 1, w - 2, h - 2, FOAM);
            rect(x + 5, y + 5, 6, 6, lit ? SUN : GOLD); /* sun on the shore */
            if (lit == 2) star(x + 8, y + 12, MINT);
        } else {
            frame(x, y, w, h, lit == 2 ? GOLD : NIGHT);
            rect(x + 1, y + 3, w - 2, 10, SEA);
            rect(x + 1, y + h - 3, w - 2, 2, SURF);
            rect(x + 2, y + 4, 5, 1, HAZE); /* one glass glint */
            if (lit) star(x + 8, y + 9, lit == 2 ? MINT : SUN);
        }
        return;
    }
    uint8_t id = art[kind];
    if (kind == WATER) {
        frame(x, y, w, h, NIGHT);
        rect(x + 1, y + 1, w - 2, 2, NIGHT);
        rect(x + 1, y + 3, w - 2, h - 5, SEA);
        rect(x + 1, y + h - 2, w - 2, 2, SURF);
        gfx_SetColor(MINT);
        for (uint8_t i = 6; i < h; i += 10) {
            gfx_HorizLine_NoClip((unsigned)(x + ((i & 4) ? 2 : w - 11)), y + i, 8);
        }
    } else if (kind == HOUSE) {
        sprite(id, x, y - 3, 2);
    } else if (kind < BOARD) {
        for (uint8_t j = 0; j < h; j += 16) {
            for (int i = 0; i < w; i += 16) sprite(id, x + i, y + j, 1);
        }
    } else if (kind == MEMORY) {
        /* A fragment glows while it waits and dims for good once it is
           part of the player: a collected echo never looks available. */
        bool found = game.p.progress & room_memory_bit(game.p.room);
        if (found) {
            rect(x + 1, y + 1, 14, 14, NIGHT);
            frame(x + 3, y + 3, 10, 10, DENIM);
            star(x + 8, y + 8, HAZE);
        } else {
            rect(x + 1, y + 1, 14, 14, INK);
            frame(x + 1, y + 1, 14, 14, GOLD);
            star(x + 8, y + 8, SUN);
        }
    } else {
        uint8_t shine = SUN;
        if (kind == KEEPER) {
            id = keeper_sprite(keeper);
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
        if (kind == CACHE && (game.p.progress & BIT(game.p.room))) {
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

/* Phase 17: one state-derived glint per relevant feature, drawn with
   the existing star and only from Player bytes — no timer, no new art,
   no second progress copy. PIP, FEN and BELL already shine at y-6
   through feature()'s generic star; their reaction sits at y-14. */
static void glint(const Stamp *s) {
    uint8_t room = game.p.room, k = s->kind;
    int x = TILE_X(s) + 40; /* +32 field offset, +8 into the tile */
    uint8_t y = TILE_Y(s) + 40;
    switch (room) {
    case BEACH:
        if (k == PIP && game.p.letter == DELIVERED)
            star(x, y - 14, SUN); /* Pip got his reply */
        break;
    case QUAY:
        if (k == FEN && game.p.letter == DELIVERED)
            star(x, y - 14, SUN); /* the post is done */
        else if (k == COLUMN && game.p.letter == DELIVERED)
            star(x, y - 6, SUN); /* the harbour lamps again */
        break;
    case WOOD:
        if (k == TREES && !s->pos && game.p.tune == 3)
            star(x + 24, y - 6, SUN); /* all three notes */
        break;
    case GROTTO:
        if (k == WATER && s->pos == ((2 << 4) | 6) &&
            (game.p.progress & BIT(GROTTO)))
            star(x + 8, y + 4, SUN); /* the morning glints */
        break;
    case STAIR:
        if (k == COLUMN && (game.p.cleared & BIT(GALE)))
            star(x, y - 6, IVORY); /* the white feather */
        break;
    case CROWN:
        if (k == BELL && (game.p.cleared & BIT(VESPER)))
            star(x, y - 14, SUN); /* above the bell's shine */
        break;
    default:
        break;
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

enum { PROMPT_X = 10, PROMPT_W = 217 - PROMPT_X, PROMPT_Y = 225 };

static void field_footer(uint8_t tile, bool full) {
    if (full) {
        rect(0, 218, 320, 22, INK);
        rect(0, 217, 320, 1, DENIM);
        text(217, 225, LILAC, "CLEAR: pause");
    } else rect(PROMPT_X, PROMPT_Y, PROMPT_W, 8, INK);
    text(10, 225, tile ? SUN : IVORY, tile ? "2nd: " : "To do: ");
    gfx_PrintString(tile ? target_name(tile) : objective());
}

static void draw_world(void) {
    const Room *room = &rooms[game.p.room];
    ground(&themes[game.p.room]);
    for (const Stamp *s = room->map; s->kind; ++s) {
        feature(s, room->keeper);
        glint(s);
    }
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

bool draw_field(bool full) {
    bool changed = false;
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
    int x = old_x + 24;
    uint8_t y = old_y + 27;
    /* A dialogue rebuild covers the entire footer and cannot start a
       walk. Capture only for an actual, movable field. */
    if (game.scene == FIELD) {
        uint8_t next = nearby();
        changed = full || next != prompt;
        if (changed) field_footer(prompt = next, full);
        gfx_GetSprite(underfoot, x, y);
    }
    rect(x + 2, y + 15, 12, 3, INK);
    /* Four-direction hero. South idle is the original sprite; the walk
       frame advances every four movement steps (7.5 Hz at the 30 Hz step
       rate) and only while the player is actually moving, so releasing
       the keys returns to the idle pose of the held direction. */
    static const uint8_t hero[4][2] = {
        [WEST] = {HERO_W, WALK_W}, [EAST] = {HERO_E, WALK_E},
        [NORTH] = {HERO_N, WALK_N}, [SOUTH] = {HERO, WALK_S},
    };
    sprite(hero[game.facing & 3][(game.walk >> 2) & 1], x, y, 1);
    return changed;
}

void sync_walk(bool changed) {
    /* Union of the old and new walker bounds for a two-pixel step. */
    gfx_BlitRectangle(gfx_screen, old_x + 22, old_y + 25, PATCH_W + 4, PATCH_H + 4);
    if (changed) gfx_BlitRectangle(gfx_screen, PROMPT_X, PROMPT_Y, PROMPT_W, 8);
}

bool stable_field(void) {
    /* A spring, chest, chime or memory can change the field behind its
       text, so returning from that dialogue repaints the whole room.
       Phase 13: a Glass Song station changes its own light (and the
       reward changes the HP meter) behind its text, so it repaints too;
       doorways keep their old stable answer. Phase 17: Fen delivers
       the letter and lights the harbour behind his text, so his
       prompt repaints as well; Pip's own glow can never change at
       Pip, so his prompt stays stable. */
    return prompt != MEMORY && prompt != FEN &&
           (prompt < SPRING || prompt > FLOWER) &&
           (prompt < POOL_KEEL || prompt > SHORE_DAWN);
}
