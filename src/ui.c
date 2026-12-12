#include <assert.h>
#include "ui.h"
#include "save.h"

void rect(int x, uint8_t y, int w, uint8_t h, uint8_t color) {
    assert(x >= 0 && w > 0 && h && x + w <= GFX_LCD_WIDTH && y + h <= GFX_LCD_HEIGHT);
    gfx_SetColor(color);
    gfx_FillRectangle_NoClip((unsigned)x, y, (unsigned)w, h);
}

void frame(int x, uint8_t y, int w, uint8_t h, uint8_t color) {
    assert(x >= 0 && w > 0 && h && x + w <= GFX_LCD_WIDTH && y + h <= GFX_LCD_HEIGHT);
    gfx_SetColor(color);
    gfx_Rectangle_NoClip((unsigned)x, y, (unsigned)w, h);
}

void star(int x, uint8_t y, uint8_t color) {
    rect(x - 2, y, 5, 1, color);
    rect(x, y - 3, 1, 7, color);
}

void text(int x, uint8_t y, uint8_t color, const char *s) {
    gfx_SetTextFGColor(color);
    gfx_PrintStringXY(s, x, y);
}

void center(int x, uint8_t y, uint8_t color, const char *s) {
    text(x - (int)(gfx_GetStringWidth(s) >> 1), y, color, s);
}

void heading(uint8_t y, const char *s) {
    gfx_SetTextScale(2, 2);
    center(160, y, SUN, s);
    gfx_SetTextScale(1, 1);
}

void footer(const char *s) {
    rect(0, 217, 320, 23, INK);
    rect(0, 217, 320, 1, DENIM);
    center(160, 225, FOAM, s);
}

void option(int x, uint8_t y, int w, const char *s, bool on) {
    if (on) {
        rect(x, y, w, 20, GOLD);
        rect(x + 1, y, w - 2, 18, SUN);
        rect(x + 8, y + 7, 5, 5, WINE);
        rect(x + 10, y + 5, 1, 9, WINE);
        rect(x + 6, y + 9, 9, 1, WINE);
    }
    text(x + 22, y + 6, on ? INK : IVORY, s);
}

void night_sky(void) {
    gfx_FillScreen(NIGHT);
    /* Additive steps instead of two integer divides per star. */
    int x = 6;
    uint8_t y = 8;
    for (uint8_t i = 0; i < 62; ++i) {
        if (!(i & 7)) star(x, y, HAZE);
        else {
            gfx_SetColor(i & 1 ? DENIM : LILAC);
            gfx_SetPixel((unsigned)x, y);
        }
        x += 97;
        if (x >= 6 + 308) x -= 308;
        y += 41;
        if (y >= 8 + 202) y -= 202;
    }
}

/* Seven rows of five bits. Set bits are coalesced into horizontal strokes. */
static const uint8_t letters[][7] = {
    {15,16,16,14, 1, 1,30}, {14,17,17,17,17,17,14},
    {17,17,17,17,17,17,14}, {16,16,16,16,16,16,31},
    {31,16,16,30,16,16,16}, {14,17,17,17,31,17,17},
    {15,16,16,16,16,16,15}, {31,16,16,30,16,16,31}
};
static const uint8_t title[] = {0, 1, 2, 3, 4, 5, 3, 3, 6, 7};

static void logo(void) {
    for (uint8_t i = 0; i < sizeof title; ++i) {
        for (uint8_t j = 0; j < 7; ++j) {
            int x = 13 + i * 30;
            uint8_t row = letters[title[i]][j];
            uint8_t y = 15 + j * 5;
            for (uint8_t b = 16; b;) {
                if (row & b) {
                    int start = x;
                    do { x += 5; b >>= 1; } while (row & b);
                    rect(start, y + 3, x - start, 6, WINE);
                    rect(start, y + 2, x - start, 5, ORANGE);
                    rect(start, y, x - start, 5, j < 4 ? IVORY : SUN);
                } else {
                    x += 5;
                    b >>= 1;
                }
            }
        }
    }
    center(160, 64, IVORY, "T H E   T I D E   B E L L");
    rect(40, 67, 38, 1, ROSE);
    rect(242, 67, 38, 1, ROSE);
    star(83, 67, SUN);
    star(237, 67, SUN);
}

static void beacon(void) {
    /* Sky, sun, horizontal cloud banks and a broken reflection. */
    static const uint8_t bands[] = {BLUE, PLUM, DUSK, ROSE, PEACH};
    for (uint8_t i = 0; i < 5; ++i) rect(0, 76 + 15 * i, 320, 15, bands[i]);
    gfx_SetColor(SUN);
    gfx_FillCircle_NoClip(112, 142, 34);
    gfx_SetColor(IVORY);
    gfx_FillCircle_NoClip(112, 142, 30);
    rect(54, 124, 51, 2, ROSE);
    rect(37, 128, 50, 3, ROSE);
    rect(126, 135, 51, 2, PEACH);
    rect(0, 139, 100, 3, PEACH);
    rect(0, 151, 320, 66, SEA);
    rect(0, 164, 320, 53, DEEP);
    rect(0, 183, 320, 34, NIGHT);
    uint8_t wave = 152, reflection = 81;
    for (uint8_t i = 0; i < 32; ++i) {
        rect((i & 7) * 37, wave, 4 + (i & 15), 2, i & 1 ? SURF : DENIM);
        rect(reflection, 151 + i * 2, 37 - i, 2, i < 7 ? SUN : ROSE);
        wave += 13;
        if (wave >= 152 + 56) wave -= 56;
        reflection += 19;
        if (reflection >= 81 + 46) reflection -= 46;
    }
    /* The leaning striped tower. */
    for (uint8_t i = 0; i < 5; ++i) {
        rect(37 - i, 106 + i * 10, 20 + i * 2, 10, INK);
        rect(44 - i, 106 + i * 10, 10 + i * 2, 10, i & 1 ? WINE : HAZE);
        rect(50 + i, 106 + i * 10, 5, 10, i & 1 ? RED : IVORY);
    }
    rect(36, 88, 22, 17, INK);
    rect(38, 93, 18, 10, ORANGE);
    rect(40, 95, 14, 6, SUN);
    rect(32, 104, 30, 4, INK);
    rect(33, 89, 28, 4, INK);
    rect(41, 85, 12, 5, INK);
    rect(46, 78, 2, 8, INK);
    star(47, 98, IVORY);
    for (uint8_t i = 0; i < 5; ++i) {
        rect(0, 146 + i * 5, 61 + i * 7, 6, INK);
        rect(52 + i * 7, 146 + i * 5, 9, 2, PLUM);
    }
    rect(0, 167, 63, 10, INK);
    rect(0, 185, 131, 5, INK);
    rect(0, 185, 131, 1, LILAC);
    for (uint8_t i = 8; i < 131; i += 26) rect(i, 181, 5, 36, INK);
    sprite(HERO, 75, 154, 2);
    star(111, 174, IVORY);
}

void draw_title(void) {
    static const char *const entries[] = {"New Game", "Continue", "Options", "Credits", "Engine test"};
    _Static_assert(sizeof entries / sizeof entries[0] == TITLE_ROWS, "Missing title entry");
    if (game.redraw == FULL) {
        night_sky();
        beacon();
        logo();
        rect(166, 84, 144, 126, INK);
        frame(168, 86, 140, 122, GOLD);
        footer("Arrows: move    2nd/ENTER: OK    CLEAR: exit");
    }
    rect(171, 89, 134, 116, NIGHT);
    for (uint8_t i = 0; i < TITLE_ROWS; ++i) {
        if (i == 1 && game.save_state < READY && game.row != 1)
            text(199, 115, HAZE, entries[i]);
        else option(177, 89 + 20 * i, 122, entries[i], game.row == i);
    }
    if (game.notice) center(238, 192, PEACH, game.notice);
    else if (game.save_state == DAMAGED) center(238, 192, PEACH, "Save damaged");
    else if (game.save_state == RECOVERED) center(238, 192, PEACH, "Backup found");
    else center(238, 192, LILAC, "SoulFallCE  " SF_VERSION);
}

void draw_settings(void) {
    if (game.redraw == FULL) {
        night_sky();
        heading(30, "OPTIONS");
        rect(33, 172, 254, 22, INK);
        center(160, 179, MINT, "Gentle: less damage, longer guard.");
        footer("2nd: change    DEL: back");
    }
    rect(62, 78, 196, 76, NIGHT);
    option(62, 78, 196, (game.settings & INSTANT) ? "Text: instant" : "Text: normal", !game.row);
    option(62, 106, 196, (game.settings & GENTLE) ? "Tide: gentle" : "Tide: standard", game.row == 1);
    option(62, 134, 196, "Back", game.row == 2);
}

void draw_credits(void) {
    night_sky();
    sprite(LIGHT, 144, 14, 2);
    heading(58, "SoulFallCE");
    center(160, 86, LILAC, "The Tide Bell   /   " SF_VERSION);
    center(160, 114, IVORY, "A game by fallendrake0-droid");
    center(160, 134, FOAM, "CE Programming  /  CEdev");
    center(160, 149, FOAM, "GraphX   KeypadC   FileIOC");
    center(160, 184, SUN, "For those who wait on the pier.");
    footer("2nd or DEL: back");
}

void draw_ending(void) {
    static const char *const names[] = {"CHORUS", "ECHO", "SILENCE", "NIGHT WATCH"};
    static const char *const first[] = {
        "Five voices carry your note to sea.",
        "The bell rings with a cracked voice.",
        "The tide parts. The sun rises.",
        "You hang your lamp in the tower."
    };
    static const char *const last[] = {
        "The stars stay up to see the sunrise.",
        "Some names come back. Some do not.",
        "Not one voice answers the morning.",
        "One by one, the boats come home."
    };
    night_sky();
    beacon();
    heading(10, names[game.ending]);
    center(160, 37, IVORY, first[game.ending]);
    center(160, 54, FOAM, last[game.ending]);
    rect(166, 89, 143, 103, INK);
    frame(169, 92, 137, 97, GOLD);
    if (game.p.letter == DELIVERED) {
        sprite(MOTH, 200, 110, 2);
        sprite(MAIL, 245, 110, 2);
        center(237, 153, SUN, "A lamp for two.");
    } else {
        sprite(LIGHT, 222, 110, 2);
        center(237, 153, SUN, "The Tide Bell");
    }
    text(184, 171, LILAC, "Voices: ");
    gfx_PrintUInt(count_bits(game.p.spared), 1);
    gfx_PrintString(" / 5");
    footer("THE END      2nd: title");
}

void item_option(int x, uint8_t y, uint8_t id) {
    bool on = game.row == id;
    option(x, y, 200, item_names[id], on);
    text(x + 166, y + 6, on ? INK : SUN, "x");
    gfx_PrintUInt(game.p.stock[id], 1);
}

void draw_pause(void) {
    bool field = game.resume == FIELD;
    if (game.redraw == FULL) {
        night_sky();
        heading(15, game.scene == LEAVE ? "LEAVE?" : game.scene == PACK ? "ITEMS" : "PAUSED");
        rect(36, 44, 248, 159, INK);
        frame(36, 44, 248, 159, DENIM);
        footer("2nd: choose    DEL: back");
    }
    rect(39, 48, 242, 150, NIGHT);
    if (game.scene == LEAVE) {
        center(160, 73, PEACH, "Unsaved progress will be lost.");
        option(69, 104, 182, "Keep playing", !game.row);
        option(69, 132, 182, "Go to title", game.row);
    } else if (game.scene == PACK) {
        hp_meter(97, 65);
        item_option(60, 97, BUN);
        item_option(60, 126, TEA);
        center(160, 175, MINT, game.notice ? game.notice : "2nd to use an item");
    } else if (!field) {
        hp_meter(97, 75);
        option(69, 104, 182, "Resume", !game.row);
        option(69, 132, 182, "Go to title", game.row);
        center(160, 174, LILAC, "Save while exploring.");
    } else {
        center(160, 55, MINT, rooms[game.p.room].name);
        option(60, 71, 200, "Resume", !game.row);
        option(60, 92, 200, "Items", game.row == 1);
        option(60, 113, 200, charms[game.p.charm], game.row == 2);
        option(60, 134, 200, "Save", game.row == 3);
        option(60, 155, 200, "Go to title", game.row == 4);
        const char *hint = objective();
        if (game.row == 2) {
            hint = game.p.letter == DELIVERED || (game.p.caches & BIT(GROTTO)) ?
                   "2nd: switch charm" : "Find a charm to equip it.";
        } else if (game.row == 3) hint = "Replaces last checkpoint";
        else if (game.p.letter == CARRIED) hint = "Letter for Fen in Lamplow";
        center(160, 183, game.notice ? SUN : LILAC, game.notice ? game.notice : hint);
    }
}
