#include <assert.h>
#include <string.h>
#include "ui.h"
#include "save.h"
#include "archive.h"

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

/* The four large panels inset their opaque interiors by 3..6 pixels.
   Stroke only the rim instead of painting thousands of covered pixels.
   The gold trim is two pixels in; blue trim sits on the outer edge. */
void border(int x, uint8_t y, int w, uint8_t h, uint8_t rim, uint8_t color) {
    for (uint8_t i = 0; i < rim; ++i)
        frame(x + i, y + i, w - 2 * i, h - 2 * i, i == (color == GOLD ? 2 : 0) ? color : INK);
}

void star(int x, uint8_t y, uint8_t color) {
    assert(x >= 2 && x < GFX_LCD_WIDTH - 2 && y >= 3 && y < GFX_LCD_HEIGHT - 3);
    gfx_SetColor(color);
    gfx_HorizLine_NoClip((unsigned)(x - 2), y, 5);
    gfx_VertLine_NoClip((unsigned)x, y - 3, 7);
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
    rect(0, 218, 320, 22, INK);
    rect(0, 217, 320, 1, DENIM);
    center(160, 225, FOAM, s);
}

bool option(int x, uint8_t y, int w, const char *s, uint8_t row) {
    if (!dirty_row(row)) return false;
    uint8_t color = IVORY;
    if (row == game.row) {
        color = INK;
        /* One gold rule: the bar is a single line just under the
           selection, so it lands inside this row's pitch and never
           reaches the next one. */
        rect(x, y + 18, w, 1, GOLD);
        gfx_VertLine_NoClip((unsigned)x, y, 18);
        gfx_VertLine_NoClip((unsigned)(x + w - 1), y, 18);
        rect(x + 1, y, w - 2, 18, SUN);
        rect(x + 8, y + 7, 5, 5, WINE);
        gfx_VertLine_NoClip((unsigned)(x + 10), y + 5, 9);
        gfx_HorizLine_NoClip((unsigned)(x + 6), y + 9, 9);
    } else {
        if (game.redraw != FULL) rect(x, y, w, 20, NIGHT);
        if (game.scene == TITLE && row == 1 && !save_usable(game.save_state))
            color = HAZE;
        /* Gallery rows without their ending read as locked. */
        if (game.scene == GALLERY && !(game.archive_mask & (uint8_t)(1u << row)))
            color = HAZE;
    }
    text(x + 22, y + 6, color, s);
    return true;
}

static void stars(uint8_t first, uint8_t limit) {
    /* Don't cover then clear the 292x86 battle or 242x150 pause
       interior. Leave the tip at y=186..187 of the star centred at y=184. */
    bool panel = game.scene >= COMMAND && game.scene <= RESPONSE;
    /* The separate bool keeps this expression inside the ez80 legaliser's
       handled patterns (a one-line OR chain trips a z80-15.0.7 backend
       bug: "unable to legalize instruction ... G_AND (s20)"). */
    bool atlas = game.scene == ATLAS;
    bool gallery = game.scene == GALLERY;
    bool journal = game.scene == JOURNAL;
    bool menu = (game.scene == PAUSED && game.resume != TEST) || game.scene == PACK ||
                game.scene == LEAVE || atlas || gallery;
    menu = menu || journal;
    /* Additive steps instead of two integer divides per star. */
    int x = 6;
    uint8_t y = 8;
    for (uint8_t i = 0; i < 62; ++i) {
        if (y >= first && y < limit && !(panel && y >= 92 && y < 183) &&
            !(menu && x >= 36 && x < 284 && y >= 44 && y < 203)) {
            if (panel && y == 184) {
                gfx_SetColor(HAZE);
                gfx_VertLine_NoClip((unsigned)x, y + 2, 2);
            } else if (!(i & 7)) star(x, y, HAZE);
            else {
                gfx_SetColor(i & 1 ? DENIM : LILAC);
                gfx_SetPixel((unsigned)x, y);
            }
        }
        x += 97;
        if (x >= 6 + 308) x -= 308;
        y += 41;
        if (y >= 8 + 202) y -= 202;
    }
}

void night_sky(void) {
    gfx_FillScreen(NIGHT);
    stars(0, 210);
}

void lower_sky(void) {
    /* Replacing the battle panel leaves the portrait and HUD intact. */
    rect(0, 92, 320, 125, NIGHT);
    stars(92, 210);
}

/* The 5x7 title art in five-pixel grid units. Merge adjoining blocks
   of the same ink. Cast the two-colour shadow only below exposed edges,
   never beneath another block. Each line is one letter, top halves
   first, then bottom halves. */
static void logo(void) {
#define B(x,y,w,h) {13+5*(x),15+5*(y),5*(w),5*(h)}
#define S(x,y,w) {13+5*(x),20+5*(y),5*(w)}
    static const struct { uint16_t x; uint8_t y, w, h; } strokes[] = {
        B(1,0,4,1), B(0,1,1,2), B(1,3,3,1),
        B(7,0,3,1), B(6,1,1,3), B(10,1,1,3),
        B(12,0,1,4), B(16,0,1,4),
        B(18,0,1,4),
        B(24,0,5,1), B(24,1,1,3), B(25,3,3,1),
        B(31,0,3,1), B(30,1,1,3), B(34,1,1,3),
        B(36,0,1,4),
        B(42,0,1,4),
        B(49,0,4,1), B(48,1,1,3),
        B(54,0,5,1), B(54,1,1,3), B(55,3,3,1),
        B(4,4,1,2), B(0,6,4,1),
        B(6,4,1,2), B(10,4,1,2), B(7,6,3,1),
        B(12,4,1,2), B(16,4,1,2), B(13,6,3,1),
        B(18,4,1,3), B(19,6,4,1),
        B(24,4,1,3),
        B(30,4,5,1), B(30,5,1,2), B(34,5,1,2),
        B(36,4,1,3), B(37,6,4,1),
        B(42,4,1,3), B(43,6,4,1),
        B(48,4,1,2), B(49,6,4,1),
        B(54,4,1,3), B(55,6,4,1)
    };
    static const struct { uint16_t x; uint8_t y, w; } shadows[] = {
        S(1,0,4), S(0,2,1), S(1,3,3), S(4,5,1), S(0,6,4),
        S(7,0,3), S(6,5,1), S(10,5,1), S(7,6,3),
        S(12,5,1), S(16,5,1), S(13,6,3),
        S(18,6,5),
        S(25,0,4), S(25,3,3), S(24,6,1),
        S(31,0,3), S(31,4,3), S(30,6,1), S(34,6,1),
        S(36,6,5),
        S(42,6,5),
        S(49,0,4), S(48,5,1), S(49,6,4),
        S(55,0,4), S(55,3,3), S(54,6,5)
    };
#undef S
#undef B
    for (uint8_t i = 0; i < sizeof strokes / sizeof strokes[0]; ++i)
        rect(strokes[i].x, strokes[i].y, strokes[i].w, strokes[i].h, strokes[i].y < 35 ? IVORY : SUN);
    for (uint8_t i = 0; i < sizeof shadows / sizeof shadows[0]; ++i) {
        rect(shadows[i].x, shadows[i].y, shadows[i].w, 2, ORANGE);
        rect(shadows[i].x, shadows[i].y + 2, shadows[i].w, 2, WINE);
    }
    center(160, 64, IVORY, "T H E   T I D E   B E L L");
    rect(40, 67, 38, 1, ROSE);
    rect(242, 67, 38, 1, ROSE);
    star(83, 67, SUN);
    star(237, 67, SUN);
}

static void beacon(void) {
    /* Include the tips of stars up to three rows below the horizon. */
    bool menu = game.scene == TITLE;
    gfx_FillScreen(NIGHT);
    stars(0, 79);
    /* The title panel covers x=166..309 from y=84 through 213 (six
       rows since the Endings row arrived). Leave its interior dark
       instead of painting the sky and water twice. */
    static const uint8_t bands[] = {BLUE, PLUM, DUSK, ROSE, PEACH};
    rect(0, 76, 320, 15, bands[0]);
    for (uint8_t i = 1; i < 5; ++i) {
        rect(0, 76 + 15 * i, menu ? 166 : 320, 15, bands[i]);
        if (menu) rect(310, 76 + 15 * i, 10, 15, bands[i]);
    }
    gfx_SetColor(SUN);
    gfx_FillCircle_NoClip(112, 142, 34);
    gfx_SetColor(IVORY);
    gfx_FillCircle_NoClip(112, 142, 30);
    rect(54, 124, 51, 2, ROSE);
    rect(37, 128, 50, 3, ROSE);
    rect(126, 135, menu ? 40 : 51, 2, PEACH);
    rect(0, 139, 100, 3, PEACH);
    rect(0, 151, menu ? 166 : 320, 13, SEA);
    rect(0, 164, menu ? 166 : 320, 19, DEEP);
    if (menu) {
        rect(310, 151, 10, 13, SEA);
        rect(310, 164, 10, 19, DEEP);
    }
    uint8_t wave = 152, reflection = 81;
    for (uint8_t i = 0; i < 32; ++i) {
        if (!menu || (i & 7) < 5)
            rect((i & 7) * 37, wave, 4 + (i & 15), 2, i & 1 ? SURF : DENIM);
        rect(reflection, 151 + i * 2, 37 - i, 2, i < 7 ? SUN : ROSE);
        wave += 13;
        if (wave >= 152 + 56) wave -= 56;
        reflection += 19;
        if (reflection >= 81 + 46) reflection -= 46;
    }
    /* Fixed strokes of the tower and pier. Resolve the slant at compile
       time instead of recomputing it on both title and ending screens. */
#define TIER(i, shade, light) \
    {37-(i),106+10*(i),20+2*(i),10,INK}, {44-(i),106+10*(i),10+2*(i),10,shade}, \
    {50+(i),106+10*(i),5,10,light}
#define LEDGE(i) {0,146+5*(i),61+7*(i),6,INK}, {52+7*(i),146+5*(i),9,2,PLUM}
    static const struct { uint8_t x, y, w, h, color; } pier[] = {
        TIER(0,HAZE,IVORY), TIER(1,WINE,RED), TIER(2,HAZE,IVORY),
        TIER(3,WINE,RED), TIER(4,HAZE,IVORY),
        {36,88,22,17,INK}, {38,93,18,10,ORANGE}, {40,95,14,6,SUN},
        {32,104,30,4,INK}, {33,89,28,4,INK}, {41,85,12,5,INK}, {46,78,2,8,INK},
        LEDGE(0), LEDGE(1), LEDGE(2), LEDGE(3), LEDGE(4),
        {0,167,63,10,INK}, {0,185,131,5,INK}, {0,185,131,1,LILAC},
        {8,181,5,36,INK}, {34,181,5,36,INK}, {60,181,5,36,INK},
        {86,181,5,36,INK}, {112,181,5,36,INK}
    };
#undef LEDGE
#undef TIER
    for (uint8_t i = 0; i < sizeof pier / sizeof pier[0]; ++i)
        rect(pier[i].x, pier[i].y, pier[i].w, pier[i].h, pier[i].color);
    star(47, 98, IVORY);
    sprite(HERO, 75, 154, 2);
    star(111, 174, IVORY);
}

/* Hints are immutable strings; no formatting, pixel reads or text copies. */
static void hint(Menu *old, uint8_t y, uint8_t color, const char *s) {
    bool title_hint = game.scene == TITLE;
    if (game.redraw != FULL) {
        if (old->hint == s) return;
        /* The title hint sits on the full-width blue horizon band at
           y76: restore that band's colour so a cold paint matches. */
        if (title_hint) rect(171, y, 134, 8, y == 76 ? BLUE : NIGHT);
        else rect(39, y, 242, 8, NIGHT);
    }
    old->hint = s;
    center(title_hint ? 238 : 160, y, color, s);
}

/* Phase 18: the title's passive checkpoint status — one copy of each
   message, used only here; NULL means show the version line. */
static const char *state_hint(uint8_t state) {
    return state == DAMAGED ? "Save damaged" :
           state == RECOVERED ? "Backup found" :
           state == IO_ERROR ? "Save unreadable" : NULL;
}

void draw_title(Menu *old) {
    static const char *const entries[] = {"New Game", "Continue", "Options", "Credits", "Engine test"};
    _Static_assert(sizeof entries / sizeof entries[0] == GALLERY_ROW, "Missing title entry");
    if (game.redraw == FULL) {
        beacon();
        logo();
        /* Six rows: the frame reaches y213 (was y209), clear of row 6
           ending at y208 and of the footer at y217. */
        border(166, 84, 144, 130, 5, GOLD);
        footer("Arrows: move    2nd/ENTER: OK    CLEAR: exit");
        rect(171, 89, 134, 2, NIGHT);
    }
    /* The Endings label is built from fixed pieces: the count comes
       from the verified archive mask across all seven ending bits, and
       an unusable archive reads n/a rather than a misleading 0/7. */
    static char endings[12];
    for (uint8_t i = 0; i < TITLE_ROWS; ++i) {
        const char *label = i < GALLERY_ROW ? entries[i] : "";
        if (i == GALLERY_ROW) {
            memcpy(endings, "Endings", 7);
            if (game.archive_status <= ARCHIVE_RECOVERED) {
                endings[7] = (char)('0' + count_bits(game.archive_mask & ARCHIVE_VALID_MASK));
                endings[8] = '/';
                endings[9] = '7';
                endings[10] = 0;
            } else memcpy(endings + 7, " n/a", 5);
            label = endings;
        }
        option(177, 89 + 20 * i, 122, label, i);
    }
    const char *notice = game.notice ? game.notice : state_hint(game.save_state);
    /* The menu now reaches y208, so the hint line sits above it on the
       horizon band where no menu or artwork pixel is drawn. */
    hint(old, 76, notice ? PEACH : LILAC, notice ? notice : "SoulFallCE  " SF_VERSION);
}

void draw_settings(void) {
    if (game.redraw == FULL) {
        night_sky();
        heading(30, "OPTIONS");
        /* The help band keeps its old rect; the wording now names all
           three Tide modes and stays inside the panel at font scale 1. */
        rect(33, 172, 254, 22, INK);
        center(160, 177, MINT, "Standard: normal. Gentle: easier.");
        center(160, 185, MINT, "Tempest: faster, shorter guard.");
        footer("2nd: change    DEL: back");
        rect(62, 78, 196, 76, NIGHT);
    }
    option(62, 78, 196, (game.settings & INSTANT) ? "Text: instant" : "Text: normal", 0);
    option(62, 106, 196,
           (game.settings & GENTLE) ? "Tide: gentle" :
           (game.settings & TEMPEST) ? "Tide: tempest" : "Tide: standard", 1);
    option(62, 134, 196, "Back", 2);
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

/* One gallery row. The gallery carries seven rows at a 17-pixel pitch
   (Phase 14), so it gets its own 15-pixel highlight instead of the
   shared option(): the fill and rules stay inside the row, the gold
   bar lands at y+15 one clear pixel above the next row, and the
   selection can never paint over its neighbour. Locked rows read as
   dim, exactly like the shared renderer. */
static bool gallery_option(int x, uint8_t y, int w, const char *s, uint8_t row) {
    if (!dirty_row(row)) return false;
    uint8_t color = IVORY;
    if (row == game.row) {
        color = INK;
        rect(x + 1, y, w - 2, 15, SUN);
        gfx_VertLine_NoClip((unsigned)x, y, 15);
        gfx_VertLine_NoClip((unsigned)(x + w - 1), y, 15);
        rect(x, y + 15, w, 1, GOLD);
        rect(x + 8, y + 5, 5, 5, WINE);
        gfx_VertLine_NoClip((unsigned)(x + 10), y + 3, 9);
        gfx_HorizLine_NoClip((unsigned)(x + 6), y + 7, 9);
    } else {
        if (game.redraw != FULL) rect(x, y, w, 16, NIGHT);
        if (!(game.archive_mask & (uint8_t)(1u << row))) color = HAZE;
    }
    text(x + 22, y + 4, color, s);
    return true;
}

/* The Endings gallery: seven archive rows (Phase 14), strictly
   read-only. Locked rows stay navigable but read as dim; the notice
   line (always cleared first, like the ending failure band) explains a
   locked row or a broken archive. Rows start at y54 with a 17-pixel
   pitch, so the seventh row ends at y171 and its bar at y171 sits
   clear of the notice band at y178 and of the frame at y196. */
void draw_gallery(void) {
    static const char *const names[] = {
        "CHORUS", "ECHO", "SILENCE", "NIGHT WATCH", "REMEMBRANCE", "DAYBREAK",
        "TIDELIGHT"
    };
    _Static_assert(sizeof names / sizeof names[0] == ENDING_COUNT,
                   "One label per ending");
    /* The backdrop and frame only on a cold paint: like the pause and
       options menus, warm frames repaint rows and text over the page
       that is already there. */
    if (game.redraw == FULL) {
        night_sky();
        heading(15, "ENDINGS");
        border(36, 44, 248, 155, 3, DENIM);
        frame(36, 47, 248, 2, SUN);
        frame(36, 196, 248, 2, SUN);
    }
    for (uint8_t i = 0; i < ENDING_COUNT; ++i)
        gallery_option(60, (uint8_t)(54 + 17 * i), 200, names[i], i);
    footer("DEL: title    2nd: view");
    /* The locked-row note clears below the seventh row (y178, text
       y179): clear of the row bar at y171 and of the frame at y196. */
    rect(60, 178, 200, 9, NIGHT);
    if (game.notice) center(160, 179, PEACH, game.notice);
}

void draw_ending(void) {
    static const char *const names[] = {
        "CHORUS", "ECHO", "SILENCE", "NIGHT WATCH", "REMEMBRANCE", "DAYBREAK",
        "TIDELIGHT"
    };
    static const char *const first[] = {
        "Five voices carry your note to sea.",
        "The bell rings with a cracked voice.",
        "The tide parts. The sun rises.",
        "You hang your lamp in the tower.",
        "The three memories ring with the bell.",
        "Every keeper's voice joins the morning.",
        "Five keepers rest; Morrow keeps the shoal."
    };
    static const char *const last[] = {
        "The stars stay up to see the sunrise.",
        "Some names come back. Some do not.",
        "Not one voice answers the morning.",
        "One by one, the boats come home.",
        "Five spared voices answer the dawn.",
        "The tide bell opens the day.",
        "Every voice belongs to the morning."
    };
    _Static_assert(sizeof names / sizeof names[0] == ENDING_COUNT &&
                   sizeof first / sizeof first[0] == ENDING_COUNT &&
                   sizeof last / sizeof last[0] == ENDING_COUNT,
                   "One text set per ending");
    /* Never let an invalid ending id index these tables. */
    if (game.ending >= ENDING_COUNT) return;
    beacon();
    heading(10, names[game.ending]);
    center(160, 37, IVORY, first[game.ending]);
    center(160, 54, FOAM, last[game.ending]);
    rect(166, 89, 143, 103, INK);
    frame(169, 92, 137, 97, GOLD);
    /* Archived: the neutral original art only, never the live letter
       state. A live ending keeps the lamp art and its statistics. The
       fifth ending is the Tide Bell with its three echoes, the sixth
       is the shore at sunrise and the seventh is the shoal at peace:
       all keep the same neutral composition either way, with only the
       caption line differing between the live run and the archive. */
    bool archived = game.end_origin == END_GALLERY;
    if (game.ending == TIDELIGHT) {
        /* Phase 14: Morrow's shore-bird at the centre, three glass
           pools below, six voices gathered around, the sun rising in
           the joined water and the bell's light reaching the shoal.
           The same neutral composition renders live and archived;
           only the caption line below ever differs. */
        sprite(GLASSBIRD, 221, 100, 2);
        rect(178, 136, 30, 10, SEA);
        frame(178, 136, 30, 10, SURF);
        rect(222, 136, 30, 10, SEA);
        frame(222, 136, 30, 10, SURF);
        rect(266, 136, 30, 10, SEA);
        frame(266, 136, 30, 10, SURF);
        star(193, 141, SUN);         /* light on each pool */
        star(237, 141, SUN);
        star(281, 141, SUN);
        star(182, 104, GOLD);        /* the six voices gathered */
        star(182, 128, GOLD);
        star(294, 104, GOLD);
        star(294, 128, GOLD);
        star(204, 97, GOLD);
        star(254, 97, GOLD);
        rect(268, 98, 24, 5, SUN);   /* the sun in the glass water */
        rect(273, 94, 14, 4, SUN);
        rect(210, 110, 2, 24, GOLD); /* the bell's light, joining */
        star(210, 106, GOLD);
        center(237, 153, SUN, "Six voices to dawn.");
    } else if (game.ending == DAYBREAK) {
        sprite(HOME, 196, 104, 2);
        rect(252, 98, 14, 22, GOLD);   /* the sun, just risen: */
        rect(247, 103, 24, 12, GOLD);  /* a plus of two bars */
        rect(180, 142, 114, 2, SURF);  /* first light on the water */
        star(188, 96, SUN);
        star(288, 118, SUN);           /* the last two stars */
        center(237, 153, SUN, "The morning opens.");
    } else if (game.ending == REMEMBRANCE) {
        sprite(LIGHT, 222, 110, 2);
        star(200, 116, GOLD);
        star(256, 116, GOLD);
        star(228, 100, GOLD);
        center(237, 153, SUN, "Three echoes");
    } else if (!archived && game.p.letter == DELIVERED) {
        sprite(MOTH, 200, 110, 2);
        sprite(MAIL, 245, 110, 2);
        center(237, 153, SUN, "A lamp for two.");
    } else {
        sprite(LIGHT, 222, 110, 2);
        center(237, 153, SUN, "The Tide Bell");
    }
    if (archived) text(184, 171, LILAC, "From the archive");
    else {
        /* Only the five story keepers count as voices on the six
           older endings: the optional Morrow spare (Phase 12) never
           changes their line. Tidelight itself requires Morrow, so
           its live line reads six of six - and an archived view
           still shows only the neutral note, never a counter. */
        text(184, 171, LILAC, "Voices: ");
        gfx_PrintUInt(count_bits((uint8_t)(game.p.spared &
                     (game.ending == TIDELIGHT ? STORY_KEEPERS | BIT(MORROW)
                                               : STORY_KEEPERS))), 1);
        gfx_PrintString(game.ending == TIDELIGHT ? " / 6" : " / 5");
    }
    footer(game.end_origin == END_GALLERY ? "THE END      2nd: gallery"
                                          : "THE END      2nd: title");
    /* A live ending whose archive write failed says so here, on every
       paint, and never claims the ending was archived. The band sits
       between the art panel (y191) and the footer (y217). */
    rect(48, 193, 224, 9, NIGHT);
    if (game.end_origin != END_GALLERY && !game.end_stored)
        text(48, 193, PEACH, "Archive save failed - DEL: retry");
}

void item_option(int x, uint8_t y, uint8_t id) {
    bool on = game.row == id;
    if (!option(x, y, 200, item_names[id], id)) return;
    text(x + 166, y + 6, on ? INK : SUN, "x");
    gfx_PrintUInt(game.p.stock[id], 1);
}

void draw_pause(Menu *old) {
    bool field = game.resume == FIELD;
    if (game.redraw == FULL) {
        night_sky();
        heading(15, game.scene == LEAVE ? "LEAVE?" : game.scene == PACK ? "ITEMS" : "PAUSED");
        border(36, 44, 248, 159, 3, DENIM);
        footer("2nd: choose    DEL: back");
        rect(39, 47, 242, 1, INK);
        rect(39, 198, 242, 2, INK);
    }
    if (game.scene == LEAVE) {
        if (game.redraw == FULL) center(160, 73, PEACH, "Unsaved progress will be lost.");
        option(69, 104, 182, "Keep playing", 0);
        option(69, 132, 182, "Go to title", 1);
    } else if (game.scene == PACK) {
        if (game.redraw == FULL || old->hp != game.p.hp) {
            rect(97, 65, 128, 8, NIGHT);
            hp_meter(97, 65);
        }
        item_option(60, 97, BUN);
        item_option(60, 126, TEA);
        hint(old, 175, MINT, game.notice ? game.notice : "2nd to use an item");
    } else if (!field) {
        if (game.redraw == FULL) {
            hp_meter(97, 75);
            center(160, 174, LILAC, "Save while exploring.");
        }
        option(69, 104, 182, "Resume", 0);
        option(69, 132, 182, "Go to title", 1);
    } else {
        /* Six rows fit by starting the list eleven pixels higher; the
           hint keeps its own line above the bottom rule. */
        if (game.redraw == FULL) center(160, 50, MINT, rooms[game.p.room].name);
        option(60, 60, 200, "Resume", 0);
        option(60, 81, 200, "Map", 1);
        option(60, 102, 200, "Items", 2);
        option(60, 123, 200,
               charms[game.p.charm < CHARM_COUNT ? game.p.charm : NONE], 3);
        option(60, 144, 200, "Save", 4);
        option(60, 165, 200, "Go to title", 5);
        const char *msg = game.notice;
        if (!msg) {
            if (game.row == 1) msg = "See the whole island";
            else if (game.row == 3) {
                /* Say only what is true right now: Tideglass unlocked
                   reads as plain switching, a reachable but locked
                   Tideglass names its Echo requirement, and a player
                   with nothing to switch keeps the old hint. */
                if (charm_unlocked(&game.p, TIDEGLASS))
                    msg = "2nd: switch charm";
                else if (charm_unlocked(&game.p, SHELL) ||
                         charm_unlocked(&game.p, LENS))
                    msg = "Echoes make Tideglass. 2nd: switch";
                else
                    msg = "Find a charm to equip it.";
            } else if (game.row == 4) msg = "Replaces last checkpoint";
            else msg = game.p.letter == CARRIED ? "Letter for Fen in Lamplow" : objective();
        }
        hint(old, 187, game.notice ? SUN : LILAC, msg);
    }
}

/* Phase 5: the world map. Seven nodes in a fixed table, connections
   visited straight from rooms[].exit, the real story locks and the live
   objective. Drawn once when the scene opens (redraw == FULL); the scene
   is read-only, so no later frame repaints it. */
static const char *const atlas_labels[ROOM_COUNT] = {
    "Beach", "Locks", "Lamplow", "Bellwood", "Grotto", "Stair", "Crown",
    "Shoal"
};
_Static_assert(sizeof atlas_labels / sizeof atlas_labels[0] == ROOM_COUNT,
               "One short label per room");

void draw_atlas(Menu *old) {
    (void)old;
    if (game.redraw != FULL) return;
    night_sky();
    heading(15, "WORLD MAP");
    border(36, 44, 248, 159, 3, DENIM);
    rect(39, 47, 242, 1, INK);
    rect(39, 198, 242, 2, INK);
    footer("2nd: journal    DEL or CLEAR: pause");
    /* The full current room name, always visible above the map. */
    center(160, 52, SUN, rooms[game.p.room].name);

    /* Connections first: nodes and label backdrops paint over the ends. */
    for (uint8_t r = 0; r < ROOM_COUNT; ++r) {
        uint8_t x1, y1;
        if (!atlas_node(r, &x1, &y1)) continue;
        for (uint8_t d = 0; d <= SOUTH; ++d) {
            uint8_t peer;
            bool shut;
            if (!atlas_link(&game.p, r, d, &peer, &shut)) continue;
            uint8_t x2, y2;
            if (!atlas_node(peer, &x2, &y2)) continue;
            gfx_SetColor(shut ? PEACH : MINT);
            gfx_Line_NoClip(x1, y1, x2, y2);
        }
    }
    for (uint8_t r = 0; r < ROOM_COUNT; ++r) {
        uint8_t x, y;
        if (!atlas_node(r, &x, &y)) continue;
        bool here = r == game.p.room;
        if (here) {
            /* A second gold rim makes the current room unmistakable. */
            frame(x - 10, y - 7, 20, 14, SUN);
        }
        rect(x - 9, y - 6, 18, 12, here ? GOLD : NIGHT);
        frame(x - 9, y - 6, 18, 12, here ? IVORY : DENIM);
        const char *label = atlas_labels[r];
        int w = (int)gfx_GetStringWidth(label);
        rect(x - w / 2 - 1, y + 7, w + 2, 10, NIGHT);
        text(x - w / 2, y + 8, here ? SUN : IVORY, label);
        /* Keeper light above the box: none, pending, beaten, spared. */
        uint8_t state = atlas_keeper(&game.p, r);
        if (state != ATLAS_NONE)
            rect(x + 7, y - 10, 3, 3,
                 state == ATLAS_SPARED ? MINT : state == ATLAS_BEATEN ? SUN : WINE);
    }
    center(160, 180, MINT, objective());
}

/* The Field Journal: a read-only overview of the live adventure, drawn
   from the Player bytes and the world tables only when the screen is
   opened. Nothing is stored, so DEL or CLEAR can simply repaint the
   map. Story progress fills the left column, the five keepers the
   right; every value is computed here, never kept in sync. */
void draw_journal(void) {
    if (game.redraw != FULL) return;
    static const char *const letters[] = {"Not carried", "Carried", "Delivered"};
    static const char *const chimes[] = {"0/3", "1/3", "2/3", "3/3"};
    static const char *const totals[] = {"0/4", "1/4", "2/4", "3/4", "4/4"};
    /* Phase 12: six keepers on ONE compact line each. A full
       "Unresolved" (80 px at font scale 1) cannot sit beside the
       longest name (Morrow ends at x244), so the states read Open,
       Down and Free - right-aligned to x280 with gfx_GetStringWidth,
       never overlapping the name and never reaching the border. The
       rows (pitch 11) end at y141, clear of Echoes at y158. */
    static const char *const kstates[] = {"", "Open", "Down", "Free"};
    static const uint8_t kcolors[] = {IVORY, WINE, GOLD, MINT};
    static const uint8_t krows[KEEPERS] = {78, 89, 100, 111, 122, 133};
    _Static_assert(sizeof krows / sizeof krows[0] == KEEPERS,
                   "One compact row per keeper");
    night_sky();
    heading(15, "FIELD JOURNAL");
    border(36, 44, 248, 159, 3, DENIM);
    rect(39, 47, 242, 1, INK);
    rect(39, 198, 242, 2, INK);
    footer("DEL or CLEAR: return to map");
    center(160, 52, SUN, rooms[game.p.room].name);
    center(160, 64, MINT, objective());

    /* Left column: label at x44, value at x104, ten pixels apart. */
    uint8_t y = 78;
    text(44, y, LILAC, "Letter");
    text(104, y, IVORY, game.p.letter <= DELIVERED ? letters[game.p.letter]
                                                      : letters[UNSENT]);
    y += 10;
    text(44, y, LILAC, "Chimes");
    text(104, y, IVORY, chimes[game.p.tune > 3 ? 3 : game.p.tune]);
    y += 10;
    text(44, y, LILAC, "Caches");
    text(104, y, IVORY, totals[journal_cache_count(&game.p)]);
    /* One line per cache room, taken from CACHE_ROOMS itself. */
    for (uint8_t r = 0; r < ROOM_COUNT; ++r) {
        if (!(CACHE_ROOMS & BIT(r))) continue;
        y += 10;
        bool found = (game.p.progress & BIT(r)) != 0;
        text(44, y, IVORY, atlas_labels[r]);
        text(104, y, found ? MINT : WINE, found ? "found" : "missing");
    }
    y += 10;
    text(44, y, LILAC, "Shell");
    text(104, y, game.p.letter == DELIVERED ? MINT : WINE,
         game.p.letter == DELIVERED ? "unlocked" : "locked");
    y += 10;
    bool lens = (game.p.progress & BIT(GROTTO)) != 0;
    text(44, y, LILAC, "Lens");
    text(104, y, lens ? MINT : WINE, lens ? "unlocked" : "locked");
    y += 10;
    bool worn = game.p.charm == SHELL || game.p.charm == LENS ||
                game.p.charm == TIDEGLASS;
    text(44, y, LILAC, "Charm");
    text(104, y, worn ? GOLD : IVORY,
         game.p.charm == SHELL ? "Shell" :
         game.p.charm == LENS ? "Lens" :
         game.p.charm == TIDEGLASS ? "Tideglass" : "None");
    y += 10;
    text(44, y, LILAC, "Pack");
    text(104, y, IVORY, "bun ");
    gfx_PrintUInt(game.p.stock[BUN], 1);
    gfx_PrintString(" tea ");
    gfx_PrintUInt(game.p.stock[TEA], 1);
    y += 10;
    text(44, y, LILAC, "HP");
    text(104, y, IVORY, "");
    gfx_PrintUInt(game.p.hp, 1);
    gfx_PrintString("/");
    gfx_PrintUInt(max_hp(&game.p), 1);

    /* Right column: each keeper on one line - name at the left of the
       column, its authoritative state right-aligned on the same line.
       A spared keeper is also cleared, so journal_keeper_state puts
       spared first; JOURNAL_UNKNOWN draws no state at all. */
    for (uint8_t k = 0; k < KEEPERS; ++k) {
        uint8_t state = journal_keeper_state(&game.p, k);
        text(196, krows[k], IVORY, keeper_names[k]);
        if (state != JOURNAL_UNKNOWN) {
            const char *label = kstates[state];
            text(280 - (int)gfx_GetStringWidth(label), krows[k],
                 kcolors[state], label);
        }
    }

    /* Phase 13: one Glass Song line in the gap between the last keeper
       row (y133, ending y141) and the Echoes block (y158). The label
       matches the left column's lilac style; the status word is
       right-aligned to x280 with gfx_GetStringWidth exactly like a
       keeper state, and reads straight from progress bit 7 — so it is
       correct in any room and changes no save or archive byte. */
    text(196, 147, LILAC, "Shoal");
    {
        bool sung = (game.p.progress & SHOAL_RESONANCE) != 0;
        const char *song = sung ? "Sung" : "Quiet";
        text(280 - (int)gfx_GetStringWidth(song), 147,
             sung ? MINT : GOLD, song);
    }

    /* Phase 8: the three echoes, a compact block below the keeper
       statuses. The count line plus one line per fragment keeps every
       row inside x196..280 and y158..192, clear of the divider; the
       longest name (Lantern) puts its status on the line beneath it,
       indented like a keeper state, so "missing" still fits. */
    static const char *const mtotals[] = {"0/3", "1/3", "2/3", "3/3"};
    static const char *const mnames[] = {"Keel", "Lantern", "Dawn"};
    static const uint8_t mrooms[3] = {BEACH, QUAY, GROTTO};
    static const uint8_t mrows[3] = {165, 172, 186};
    uint8_t found = journal_memory_count(&game.p);
    text(196, 158, LILAC, "Echoes");
    text(247, 158, IVORY, mtotals[found > 3 ? 3 : found]);
    for (uint8_t i = 0; i < 3; ++i) {
        bool held = (game.p.progress & room_memory_bit(mrooms[i])) != 0;
        text(196, mrows[i], IVORY, mnames[i]);
        if (i == 1) text(200, 179, held ? MINT : WINE, held ? "found" : "missing");
        else text(231, mrows[i], held ? MINT : WINE, held ? "found" : "missing");
    }
}
