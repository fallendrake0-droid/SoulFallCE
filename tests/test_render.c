#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <graphx.h>
#include "art.h"
#include "game.h"
#include "render.h"
#include "save.h"
#include "archive.h"

/* Compare the incremental renderer to a cold paint from the same live
   state. Store short sequences only on the host, so reference paints
   cannot disturb the real renderer's private two-page history. */
enum { PIXELS = GFX_LCD_WIDTH * GFX_LCD_HEIGHT, LIMIT = 256 };
static struct { Game state; uint8_t pixels[PIXELS]; } shots[LIMIT];
static unsigned count, checked;
static const Timing timer = { .fps = 30 };
static const Input idle;

uint8_t save_load(Player *out) { (void)out; return MISSING; }
bool save_write(const Player *p) { return p->hp != 0; }
/* The renderer never touches archive storage: the title and gallery
   tests seed game.archive_* directly and these only satisfy the link. */
uint8_t archive_load(uint8_t *ending_mask) {
    if (ending_mask) *ending_mask = 0;
    return ARCHIVE_MISSING;
}
bool archive_record(uint8_t ending, uint8_t *ending_mask) {
    (void)ending;
    (void)ending_mask;
    return false;
}

static void start(void) {
    game_init();
    render_init();
    count = 0;
}

static void paint(void) {
    if (game.redraw == STILL) return;
    assert(count < LIMIT);
    Game *state = &shots[count].state;
    *state = game;
    if (count && game.scene == TALK) {
        /* A chest/chime changes behind the dialogue only on returning
           to the field or rebuilding it after pause. HP changes at
           once only through the WELL face, which redraws its own
           meter; the Glass Song sequence counter is transient world
           state that must stay at the value the kept room shows. */
        const Game *last = &shots[count - 1].state;
        if (last->scene == FIELD || last->scene == TALK) {
            state->p.progress = last->p.progress;
            state->p.tune = last->p.tune;
            state->shoal_step = last->shoal_step;
            /* Phase 17: Fen's delivery lights the harbour behind his
               text exactly like a chest or a chime — the field shows
               it on return, never through the dialogue box. */
            state->p.letter = last->p.letter;
            if (game.talk.face != WELL) state->p.hp = last->p.hp;
        }
    }
    swaps = copied = filled = 0;
    render(&idle, &timer);
    assert(swaps == 1);
    /* Even the largest cold room must not refill a covered field or
       immediately mirror the whole page. */
    if (game.scene == FIELD && game.redraw == FULL) assert(!copied && filled < 130000);
    if (game.redraw == MOTION && count && shots[count - 1].state.redraw == MOTION) {
        /* Warm frames must not fall back to a screen or arena clear. */
        if (game.scene == STRIKE) assert(!copied && filled <= 600);
        if (game.scene == DODGE) assert(!copied && filled < 5000);
        if (game.scene == FIELD) assert(copied <= 20*22 + 207*8 && filled < 2000);
        if (game.scene == TITLE || game.scene == PAUSED) assert(!copied && filled < 11000);
    }
    memcpy(shots[count++].pixels, lcd, PIXELS);
}

/* Each call supplies a fresh press or a keyless tick. Edge detection
   and held-key semantics are exercised separately in test_engine.c. */
static void press(uint8_t keys) {
    Input input = { .play = {keys, keys} };
    assert(game_step(&input));
    paint();
}

static void compare(void) {
    render_shutdown();
    for (unsigned i = 0; i < count; ++i) {
        game = shots[i].state;
        game.redraw = FULL;
        render_init();
        render(&idle, &timer);
        if (memcmp(shots[i].pixels, lcd, PIXELS)) {
            unsigned n = 0;
            while (shots[i].pixels[n] == lcd[n]) ++n;
            fprintf(stderr, "frame %u, scene %u row %u: (%u,%u) incremental %c, cold %c\n",
                    i, game.scene, game.row, n % GFX_LCD_WIDTH, n / GFX_LCD_WIDTH,
                    shots[i].pixels[n], lcd[n]);
            assert(0);
        }
        assert(!memchr(lcd, 0, PIXELS));
        render_shutdown();
    }
    checked += count;
}

static void actor(unsigned x, unsigned y, unsigned width, const char *rows) {
    /* Check the two small sprites against their 3.1 source indices,
       with the unpainted pixels showing the arena floor. */
    for (unsigned dy = 0; dy < width; ++dy) {
        for (unsigned dx = 0; dx < width; ++dx) {
            char expected = *rows++;
            assert(lcd[(y + dy) * GFX_LCD_WIDTH + x + dx] == (expected == '.' ? INK : expected));
        }
    }
    assert(!*rows);
}

static void assets(void) {
    /* FNV-1a of each 3.1 sprite's original 256 ASCII indices. Check
       transparency, all RLET runs and every pixel of doubled art. */
    static const uint32_t original[ART_COUNT] = {
        [HERO] = 0xeac69ff9u, [LIGHT] = 0xf3244c0au, [STONE] = 0xf388d8e6u,
        [FIR] = 0x23646a26u, [GEM] = 0x819cc0b7u, [HOME] = 0xf8ae74cdu,
        [LAMP] = 0x641d04f0u, [SIGN] = 0xb76e124fu, [MOTH] = 0x23ab0c86u,
        [MAIL] = 0x5594e2b5u, [WELL] = 0xbb61e6e6u, [BOX] = 0xca5ae3b1u,
        [CHIME] = 0x2c5e51a1u, [CRAB] = 0xbf1420c4u, [DEER] = 0x1b053f5bu,
        [SQUID] = 0x55c58d7cu, [HERON] = 0x1ce2fea2u, [DRAGON] = 0xa426bd75u,
        /* Phase 4: four-direction hero - south idle is HERO itself. */
        [WALK_S] = 0x8ed19b09u, [HERO_N] = 0x51bb81e5u,
        [WALK_N] = 0x894507b5u, [HERO_W] = 0xd768dd36u,
        [WALK_W] = 0x9fec11f6u, [HERO_E] = 0x21757db2u,
        [WALK_E] = 0xe06e3b52u,
        /* Phase 12: Morrow's appended shore-bird portrait. Every
           earlier hash above is preserved byte for byte. */
        [GLASSBIRD] = 0x5ae1faabu
    };
    for (unsigned id = 0; id < ART_COUNT; ++id) {
        unsigned scale = id == LIGHT || id == HOME ? 2 : 1;
        unsigned size = 16 * scale;
        render_init();
        sprite(id, 320 - size, 240 - size, scale);
        gfx_SwapDraw();
        uint32_t hash = 2166136261u;
        for (unsigned y = 240 - size; y < 240; y += scale) {
            for (unsigned x = 320 - size; x < 320; x += scale) {
                unsigned i = y * 320 + x;
                uint8_t c = lcd[i];
                if (scale == 2) assert(lcd[i+1] == c && lcd[i+320] == c && lcd[i+321] == c);
                hash = (hash ^ (c ? c : '.')) * 16777619u;
            }
        }
        assert(hash == original[id]);
        render_shutdown();
    }
    start();
    new_game();
    battle_start(CLACK);
    soul_begin();
    Soul *s = &game.battle.soul;
    s->x = s->y = 4;
    s->count = 1;
    s->shots[0] = (Shot){ARENA_W - 4, ARENA_H - 4, 0, 0};
    paint();
    actor(76, 96, 9, "....I...." "...III..." "..IIHII.." ".IIHHHII." "IIHHHHHII"
                     ".JIIHIIJ." "..JIIIJ.." "...JIJ..." "....J....");
    actor(76 + ARENA_W - 7, 96 + ARENA_H - 7, 7,
          "..LLL.." ".LPPPL." "LPQQQPL" "LPQHQPL" "LPQQQPL" ".LPPPL." "..LLL..");
    compare();
    puts("ok: original palette, 26 decoded sprites and both arena sprites at the edges");
}

static void counter(void) {
    static const unsigned frame[] = {9, 10, 9999, 10000, 0xffffff, 0, 1, 0xffffff, 3};
    Timing t = timer;
    start();
    screen(TEST);
    for (unsigned i = 0; i < sizeof frame / sizeof frame[0]; ++i) {
        /* The last pair crosses rollover while paused. First preserve the
           entire eight-digit counter, then resume with a narrow number. */
        if (i == 8) {
            Input mode = { .aux = {AUX_MODE, AUX_MODE} };
            assert(game_step(&mode) && game.scene == PAUSED);
            render(&mode, &t);
            assert(!memcmp(lcd + 124*320, shots[i-1].pixels + 124*320, 8*320));
            assert(game_step(&mode) && game.scene == TEST);
        } else if (i) assert(game_step(&idle));
        t.frames = frame[i];
        swaps = copied = 0;
        render(&idle, &t);
        assert(swaps == !i);
        if (i > 1 && i < 8) assert(copied <= 64*8);
        memcpy(shots[count++].pixels, lcd, PIXELS);
    }
    render_shutdown();
    for (unsigned i = 0; i < count; ++i) {
        render_init();
        t.frames = frame[i];
        game.redraw = FULL;
        render(&idle, &t);
        assert(!memcmp(lcd, shots[i].pixels, PIXELS));
        render_shutdown();
    }
    checked += count;
    puts("ok: in-place Engine test counter across digit changes, wrap and pause");
}

static void menus(void) {
    start();
    press(0);
    press(DOWN); press(OK); press(UP); press(DOWN); press(DOWN); press(OK);
    assert(game.scene == OPTIONS);
    press(OK); press(DOWN); press(OK); press(UP); press(DOWN); press(DOWN);
    press(OK); press(DOWN); press(OK); press(BACK);
    assert(game.scene == TITLE);
    new_game();
    game.p.hp = 1;
    game.p.letter = DELIVERED;
    game.p.progress = BIT(GROTTO);
    paint();
    press(CLEAR); press(DOWN); press(DOWN); press(OK);
    assert(game.scene == PACK);
    press(OK); press(OK); press(DOWN); press(OK); press(UP); press(OK);
    press(BACK); press(DOWN); press(OK); press(OK); press(UP); press(DOWN);
    press(OK); press(DOWN); press(OK); press(DOWN); press(OK);
    assert(game.scene == LEAVE);
    press(DOWN); press(UP); press(BACK); press(BACK);
    assert(game.scene == FIELD && game.p.hp == 20);
    compare();
    puts("ok: hidden-page menu rows, toggles, notices, items, HP, charm and pause");
}

/* Count pixels of one colour inside a half-open box. */
static unsigned box_count(uint8_t color, int x0, int y0, int x1, int y1) {
    unsigned n = 0;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
            if (lcd[y * GFX_LCD_WIDTH + x] == color) ++n;
    return n;
}

/* Non-background (anything but INK) pixels in a box: sprite presence. */
static unsigned box_inkless(int x0, int y0, int x1, int y1) {
    unsigned n = 0;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
            if (lcd[y * GFX_LCD_WIDTH + x] != INK) ++n;
    return n;
}

/* Phase 6: the six-row title on the real renderer, the Endings gallery
   with locked/unlocked rows and notices, and the archived ending view
   (neutral art, no live statistics) against the live ending. */
static void gallery_view(void) {
    start();
    press(0); /* boot -> title */
    /* The archive stub always reports empty: seed the fields the
       renderer actually reads, as the game does after archive_load. */
    game.archive_status = ARCHIVE_READY;
    game.archive_mask = BIT(CHORUS) | BIT(SILENCE);
    game.redraw = FULL;
    paint();

    /* The sixth row sits inside the panel: its label is drawn, and the
       hint line has moved off the old y192 row onto the horizon band
       at y76 where nothing else is painted. */
    assert(box_count(IVORY, 199, 195, 290, 203) > 30);     /* row 6 label */
    assert(box_count(LILAC, 177, 76, 300, 84) > 20);       /* hint at y76 */
    assert(box_count(FOAM, 8, 224, 312, 232) > 40);        /* footer intact */
    assert(box_count(LILAC, 171, 192, 305, 200) == 0);     /* old row clear */
    assert(box_count(PEACH, 171, 192, 305, 200) == 0);
    press(DOWN); press(DOWN); press(DOWN); press(DOWN); press(DOWN);
    assert(game.row == GALLERY_ROW);
    assert(box_count(SUN, 178, 189, 298, 207) > 100);      /* selected row 6 */
    assert(box_count(GOLD, 177, 207, 299, 209) > 100);     /* its gold bar */

    /* Open the gallery from the Endings row. */
    press(OK);
    assert(game.scene == GALLERY);
    assert(box_count(SUN, 90, 15, 230, 32) > 40);          /* ENDINGS heading */
    assert(box_count(DENIM, 36, 44, 284, 45) == 248);      /* panel border */
    assert(box_count(FOAM, 8, 224, 312, 232) > 40);        /* gallery footer */
    /* Phase 14: seven rows at y54 + 17*i; row labels sit at y+4. */
    assert(box_count(HAZE, 82, 75, 250, 84) > 20);         /* ECHO locked */
    assert(box_count(IVORY, 82, 92, 250, 101) > 20);       /* SILENCE unlocked */
    press(DOWN); /* first cursor change completes the page swap */
    assert(game.scene == GALLERY && game.row == 1);
    assert(box_count(SUN, 61, 71, 259, 86) > 2000);        /* selected row 2 */

    /* A locked row explains itself instead of opening; the notice
       band moved below the sixth row (y178, text y179) in Phase 11. */
    press(OK);
    assert(game.scene == GALLERY && game.notice);
    assert(box_count(PEACH, 60, 179, 260, 187) > 30);      /* notice line */

    /* The archived view: neutral art only, even with a delivered
       letter, and the archive note extends past the live statistics. */
    press(UP);   /* row 0, CHORUS (unlocked) */
    press(OK);
    assert(game.scene == ENDING && game.end_origin == END_GALLERY);
    game.p.letter = DELIVERED;
    game.redraw = FULL;
    paint();
    assert(box_inkless(200, 110, 220, 140) == 0);          /* no MOTH */
    assert(box_inkless(222, 110, 246, 140) > 20);          /* LIGHT sprite */
    assert(box_count(LILAC, 272, 171, 306, 179) > 10);     /* archive note */
    assert(box_count(SUN, 230, 151, 268, 159) > 10);       /* Tide Bell */

    /* The live ending keeps the letter art and the voice statistics. */
    game.end_origin = END_LIVE;
    game.redraw = FULL;
    paint();
    assert(box_inkless(200, 110, 220, 140) > 20);          /* MOTH present */
    assert(box_count(LILAC, 184, 171, 268, 179) > 30);     /* Voices line */
    assert(box_count(LILAC, 272, 171, 306, 179) == 0);     /* no note past it */

    /* Back to the gallery row, then out to the Endings row. */
    game.end_origin = END_GALLERY;
    game.redraw = FULL;
    paint();
    press(BACK);
    assert(game.scene == GALLERY && game.row == 0);
    press(BACK);
    assert(game.scene == TITLE && game.row == GALLERY_ROW);
    compare();
    puts("ok: six-row title bounds, gallery locks and notices, archived neutral view, live statistics");
}

/* Phase 5: the world map on the real renderer. Deterministic nodes,
   connection colours from the live locks, keeper lights, the objective
   line, clean return to the pause menu and a re-open after progress. */
static void atlas_view(void) {
    start();
    press(0);
    new_game();
    paint();
    press(CLEAR);           /* pause */
    press(DOWN);            /* Map row */
    press(OK);              /* open the atlas */
    assert(game.scene == ATLAS);
    assert(copied == 0 && filled < 100000); /* one cold screen, no mirror */
    /* Current room: gold fill plus the outer sun rim on the left. */
    assert(lcd[122 * GFX_LCD_WIDTH + 66] == GOLD);
    assert(lcd[122 * GFX_LCD_WIDTH + 56] == SUN);
    assert(lcd[130 * GFX_LCD_WIDTH + 66] == SUN); /* "Beach" label */
    /* Connections: beach->locks open (mint), locks->quay gated (peach),
       quay->stair gated, stair->crown gated, quay->grotto open. */
    assert(lcd[122 * GFX_LCD_WIDTH + 90] == MINT);
    assert(lcd[122 * GFX_LCD_WIDTH + 138] == PEACH);
    assert(lcd[122 * GFX_LCD_WIDTH + 185] == MINT);
    assert(lcd[114 * GFX_LCD_WIDTH + 162] == PEACH); /* clear of labels */
    assert(lcd[88 * GFX_LCD_WIDTH + 162] == PEACH);
    assert(lcd[145 * GFX_LCD_WIDTH + 162] == MINT);
    /* Keeper lights: Clack pending (wine) over Salt Locks, nothing on
       the keeper-less beach node. */
    assert(lcd[112 * GFX_LCD_WIDTH + 121] == WINE);
    assert(lcd[112 * GFX_LCD_WIDTH + 73] == NIGHT);
    /* The live objective sits on its own line. */
    bool goal = false;
    for (unsigned x = 100; x < 220; ++x)
        for (unsigned y = 180; y < 188; ++y)
            if (lcd[y * GFX_LCD_WIDTH + x] == MINT) goal = true;
    assert(goal);

    /* Story progress re-opens on the updated world. */
    game.p.cleared = ALL_KEEPERS;
    press(BACK);            /* pause, Map row */
    assert(game.scene == PAUSED && game.row == 1);
    press(UP); press(OK);   /* resume */
    assert(game.scene == FIELD);
    press(CLEAR); press(DOWN); press(OK);
    assert(game.scene == ATLAS);
    assert(lcd[122 * GFX_LCD_WIDTH + 138] == MINT);  /* locks now open */
    assert(lcd[114 * GFX_LCD_WIDTH + 162] == MINT);  /* stair now open */
    assert(lcd[88 * GFX_LCD_WIDTH + 162] == MINT);   /* crown now open */
    assert(lcd[112 * GFX_LCD_WIDTH + 121] == SUN);   /* Clack beaten */
    /* Close and resume; the field and its HUD come back intact. */
    press(CLEAR);
    assert(game.scene == PAUSED && game.row == 1);
    press(BACK);
    assert(game.scene == FIELD);
    compare();
    puts("ok: world map pixels, connection colours, keeper lights, objective and return");
}

/* Phase 7: the Field Journal on the real renderer. The route from the
   field pause through the map, every derived value in both columns,
   exact-string letter/chime/cache probes, column bounds, the map
   footer's new control, and a byte-identical map after the round trip. */
static void journal_view(void) {
    static uint8_t map_pixels[PIXELS];
    static uint8_t snap[PIXELS];
    start();
    press(0); /* boot -> title */
    new_game();
    Player original = game.p;
    paint();
    press(CLEAR);      /* pause */
    press(DOWN);       /* Map row */
    press(OK);         /* world map */
    assert(game.scene == ATLAS);
    /* The map footer advertises the journal control. */
    int fw = (int)gfx_GetStringWidth("2nd: journal    DEL or CLEAR: pause");
    assert(box_count(FOAM, 160 - fw / 2, 224, 160 - fw / 2 + fw, 232) > 40);
    memcpy(map_pixels, lcd, PIXELS);

    press(OK);         /* field journal */
    assert(game.scene == JOURNAL);
    assert(game.redraw == FULL);
    /* Header, panel and footer. */
    assert(box_count(SUN, 70, 15, 250, 32) > 40);          /* FIELD JOURNAL */
    assert(box_count(DENIM, 36, 44, 284, 45) == 248);      /* panel border */
    int jw = (int)gfx_GetStringWidth("DEL or CLEAR: return to map");
    assert(box_count(FOAM, 160 - jw / 2, 224, 160 - jw / 2 + jw, 232) > 40);
    /* Current room and live objective near the top. */
    assert(box_count(SUN, 112, 52, 208, 60) > 40);         /* Wreck Beach */
    assert(box_count(MINT, 100, 64, 220, 72) > 60);        /* East to the locks */
    /* Fresh game: letter not carried, 0/3 chimes, 0/4 caches, both
       charms locked, no charm, empty pack, full HP. */
    assert(box_count(LILAC, 44, 78, 100, 86) > 30);        /* Letter label */
    int lw = (int)gfx_GetStringWidth("Not carried");
    assert(box_count(IVORY, 104, 78, 104 + lw, 86) > 40);  /* exact word */
    assert(box_count(IVORY, 104 + lw, 78, 193, 86) == 0);  /* and no more */
    assert(box_count(IVORY, 104, 88, 132, 96) > 15);       /* 0/3 */
    assert(box_count(IVORY, 104, 98, 132, 106) > 15);      /* 0/4 */
    static const uint8_t crows[4] = {108, 118, 128, 138};
    for (unsigned i = 0; i < 4; ++i) {
        assert(box_count(IVORY, 44, crows[i], 100, crows[i] + 8) > 20);
        assert(box_count(WINE, 104, crows[i], 170, crows[i] + 8) > 20);
    }
    assert(box_count(WINE, 104, 148, 170, 156) > 20);      /* Shell locked */
    assert(box_count(WINE, 104, 158, 170, 166) > 20);      /* Lens locked */
    assert(box_count(IVORY, 104, 168, 140, 176) > 20);     /* Charm: None */
    assert(box_count(IVORY, 104, 178, 180, 186) > 40);     /* bun 0 tea 0 */
    assert(box_count(IVORY, 104, 188, 150, 196) > 30);     /* 20/20 */
    /* All six keepers on one compact line each (Phase 12): name at
       the left of the column, the 32 px state word right-aligned to
       x280 on the same line. */
    static const uint8_t krows[6] = {78, 89, 100, 111, 122, 133};
    for (unsigned k = 0; k < 6; ++k) {
        assert(box_count(IVORY, 196, krows[k], 245, krows[k] + 8) > 25);
        assert(box_count(WINE, 248, krows[k], 281, krows[k] + 8) > 20);
        assert(box_count(IVORY, 248, krows[k], 281, krows[k] + 8) == 0);
    }
    /* Column gutter and bounds: no value text crosses into the right
       column, no keeper text reaches the border, no line runs below
       the panel, and the in-panel star suppression keeps the quiet
       rows truly quiet. */
    assert(box_count(IVORY, 193, 78, 196, 196) == 0);
    assert(box_count(LILAC, 193, 78, 196, 196) == 0);
    assert(box_count(WINE, 281, 44, 284, 203) == 0);
    assert(box_count(IVORY, 281, 44, 284, 203) == 0);
    assert(box_count(IVORY, 44, 196, 276, 198) == 0);
    assert(box_count(LILAC, 36, 196, 284, 198) == 0);
    assert(box_count(DENIM, 40, 196, 280, 198) == 0);
    /* Phase 8: the echo block replaces the old quiet band at
       y158..192 (the star-suppression guard moves to y193..195). */
    assert(box_count(LILAC, 196, 158, 244, 165) > 30);     /* Echoes label */
    assert(box_count(IVORY, 247, 158, 271, 165) > 15);     /* 0/3 count */
    assert(box_count(IVORY, 196, 165, 225, 172) > 20);     /* Keel */
    assert(box_count(WINE, 231, 165, 281, 172) > 20);      /* missing */
    assert(box_count(IVORY, 196, 172, 251, 179) > 30);     /* Lantern */
    assert(box_count(WINE, 200, 179, 250, 186) > 20);      /* missing */
    assert(box_count(IVORY, 196, 186, 228, 193) > 20);     /* Dawn */
    assert(box_count(WINE, 231, 186, 281, 193) > 20);      /* missing */
    assert(box_count(MINT, 231, 165, 281, 172) == 0);      /* no false found */
    /* The rows below the block stay quiet: in-panel stars never
       appear between the last line and the divider. */
    assert(box_count(IVORY, 196, 193, 280, 196) == 0);
    assert(box_count(LILAC, 196, 193, 280, 196) == 0);
    assert(box_count(DENIM, 196, 193, 280, 196) == 0);

    /* An idle journal frame redraws nothing at all. */
    press(0);
    assert(game.scene == JOURNAL && game.redraw == STILL);

    /* Letter: exact word, tail cleared, across all three states. */
    game.p.letter = CARRIED;
    game.redraw = FULL;
    paint();
    int cw = (int)gfx_GetStringWidth("Carried");
    assert(box_count(IVORY, 104, 78, 104 + cw, 86) > 40);
    assert(box_count(IVORY, 104 + cw, 78, 193, 86) == 0);
    game.p.letter = DELIVERED;
    game.redraw = FULL;
    paint();
    int dw = (int)gfx_GetStringWidth("Delivered");
    assert(box_count(IVORY, 104, 78, 104 + dw, 86) > 40);
    assert(box_count(IVORY, 104 + dw, 78, 193, 86) == 0);
    /* A delivered letter also unlocks Shell. */
    assert(box_count(MINT, 104, 148, 170, 156) > 20);

    /* Chimes: all four values, each repaint changing the value row. */
    memcpy(snap, lcd, PIXELS);
    for (uint8_t t = 1; t <= 3; ++t) {
        game.p.tune = t;
        game.redraw = FULL;
        paint();
        assert(memcmp(snap + 88 * GFX_LCD_WIDTH, lcd + 88 * GFX_LCD_WIDTH,
                      8 * GFX_LCD_WIDTH));
        memcpy(snap, lcd, PIXELS);
    }
    int tw = (int)gfx_GetStringWidth("3/3");
    assert(box_count(IVORY, 104, 88, 104 + tw, 96) > 15);
    assert(box_count(IVORY, 104 + tw, 88, 193, 96) == 0);
    game.p.tune = 0;

    /* Caches: every one of the 16 combinations shows the right found
       or missing word on each of the four location lines. */
    static const uint8_t cache_rooms[4] = {BEACH, LOCKS, GROTTO, STAIR};
    for (uint8_t m = 0; m < 16; ++m) {
        uint8_t bits = 0;
        for (uint8_t i = 0; i < 4; ++i)
            if (m & (1u << i)) bits |= (uint8_t)BIT(cache_rooms[i]);
        game.p.progress = bits;
        game.redraw = FULL;
        paint();
        for (unsigned i = 0; i < 4; ++i) {
            bool found = (m & (1u << i)) != 0;
            assert(box_count(found ? MINT : WINE, 104, crows[i], 170,
                             crows[i] + 8) > 20);
            assert(box_count(found ? WINE : MINT, 104, crows[i], 170,
                             crows[i] + 8) == 0);
        }
        assert(box_count(IVORY, 104, 98, 132, 106) > 15); /* n/4 total */
    }

    /* All eight memory-flag combinations: the count line and each
       fragment's found/missing word track the live progress byte,
       while the four-cache total above never moves off 4/4. */
    static const uint8_t mbits[3] = {MEMORY_KEEL, MEMORY_LANTERN, MEMORY_DAWN};
    for (uint8_t m = 0; m < 8; ++m) {
        uint8_t bits = 0x33; /* every cache found, echoes vary */
        uint8_t expect = 0;
        for (uint8_t i = 0; i < 3; ++i)
            if (m & (1u << i)) {
                bits |= mbits[i];
                ++expect;
            }
        game.p.progress = bits;
        game.redraw = FULL;
        paint();
        int nw = (int)gfx_GetStringWidth(expect == 3 ? "3/3" :
                                          expect == 2 ? "2/3" :
                                          expect == 1 ? "1/3" : "0/3");
        assert(box_count(IVORY, 247, 158, 247 + nw, 165) > 15);
        assert(box_count(IVORY, 104, 98, 132, 106) > 15);  /* caches 4/4 */
        for (uint8_t i = 0; i < 3; ++i) {
            bool held = (m & (1u << i)) != 0;
            int y = i == 0 ? 165 : i == 1 ? 179 : 186;
            int x0 = i == 1 ? 200 : 231;
            int x1 = i == 1 ? 250 : 281;
            assert(box_count(held ? MINT : WINE, x0, y, x1, y + 7) > 20);
            assert(box_count(held ? WINE : MINT, x0, y, x1, y + 7) == 0);
        }
    }

    /* Lens unlocks with the Ink Grotto cache; equipped shows in gold. */
    game.p.progress = BIT(GROTTO);
    game.redraw = FULL;
    paint();
    assert(box_count(MINT, 104, 158, 170, 166) > 20);      /* Lens unlocked */
    game.p.charm = LENS;
    game.redraw = FULL;
    paint();
    assert(box_count(GOLD, 104, 168, 140, 176) > 20);      /* Charm: Lens */
    assert(box_count(IVORY, 104, 168, 140, 176) == 0);
    game.p.charm = NONE;

    /* Inventory and HP track the live player. */
    game.p.stock[BUN] = 3;
    game.p.stock[TEA] = 2;
    game.p.hp = 17;
    game.redraw = FULL;
    paint();
    assert(box_count(IVORY, 104, 178, 180, 186) > 40);
    assert(box_count(IVORY, 104, 188, 150, 196) > 30);

    /* Keeper states: defeated in gold, spared in mint, never a fourth
       state and never a stale colour underneath. */
    game.p.cleared = ALL_KEEPERS;
    game.redraw = FULL;
    paint();
    for (unsigned k = 0; k < 6; ++k) {
        assert(box_count(GOLD, 248, krows[k], 281, krows[k] + 8) > 20);
        assert(box_count(WINE, 248, krows[k], 281, krows[k] + 8) == 0);
    }
    game.p.spared = ALL_KEEPERS;
    game.redraw = FULL;
    paint();
    for (unsigned k = 0; k < 6; ++k) {
        assert(box_count(MINT, 248, krows[k], 281, krows[k] + 8) > 20);
        assert(box_count(GOLD, 248, krows[k], 281, krows[k] + 8) == 0);
    }

    /* Reopening after progress changes shows the fresh objective too. */
    game.p.room = CROWN;
    game.p.cleared = ALL_KEEPERS | BIT(VESPER);
    game.redraw = FULL;
    paint();
    assert(box_count(SUN, 130, 52, 195, 60) > 30);         /* Bell Crown */
    assert(box_count(MINT, 110, 64, 215, 72) > 60);        /* Touch the Bell */

    /* Back to the map: with the live state restored to what the map
       first saw, the repaint must be byte-identical, so the journal
       left no ghost pixels behind. */
    game.p = original;
    press(BACK);
    assert(game.scene == ATLAS);
    assert(!memcmp(map_pixels, lcd, PIXELS));
    /* And out to the pause menu, then resume the field. */
    press(BACK);
    assert(game.scene == PAUSED && game.row == 1);
    press(UP); press(OK);
    assert(game.scene == FIELD);
    compare();
    puts("ok: journal route, columns, derived values, bounds and map return");
}

static void walking(void) {
    start();
    new_game();
    game.settings = INSTANT;
    paint();
    /* The first step after dismissal can cross the dialogue placement
       boundary in either direction. Also reopen without walking. */
    press(OK); press(OK); press(UP);
    assert(game.p.y == 78);
    press(OK); press(OK); press(OK); press(OK); press(DOWN);
    assert(game.p.y == 80);
    for (int i = 0; i < 105; ++i) press(RIGHT | UP);
    for (int i = 0; i < 38; ++i) press(DOWN);
    compare();
    puts("ok: instant overlay repair across y=80, diagonal steps, walls and prompts");
}

static void near_tile(uint8_t room, uint8_t tile) {
    new_game();
    game.p.room = room;
    game.p.hp = 3;
    for (uint8_t y = 8; y <= 152; y += 8) {
        for (int x = 8; x <= 248; x += 8) {
            game.p.x = x;
            game.p.y = y;
            if (can_stand(room, x, y) && nearby() == tile) return;
        }
    }
    assert(0);
}

static void dialogue(void) {
    static const uint8_t scenes[][2] = {
        {BEACH, PIP}, {BEACH, MEMORY}, {LOCKS, BOARD}, {QUAY, SPRING},
        {QUAY, FEN}, {QUAY, MEMORY},
        {WOOD, RAIN}, {WOOD, BUDDING}, {WOOD, FLOWER}, {GROTTO, CACHE},
        {GROTTO, MEMORY}, {STAIR, CACHE}, {CROWN, BELL}, {SHOAL, BOARD}
    };
    for (unsigned i = 0; i < sizeof scenes / sizeof scenes[0]; ++i) {
        for (int instant = 0; instant <= 1; ++instant) {
            start();
            uint8_t tile = scenes[i][1];
            near_tile(scenes[i][0], tile);
            game.settings = instant ? INSTANT : 0;
            if (tile == FEN) game.p.letter = CARRIED;
            if (tile == BELL) game.p.cleared = ALL_KEEPERS;
            if (tile >= RAIN && tile <= FLOWER) game.p.tune = tile - RAIN;
            paint();
            press(OK);
            assert(game.scene == TALK);
            if (instant && game.talk.choice) {
                /* Back without a cursor move can present the intact room.
                   Reopen, then change the selection on both pages. */
                press(BACK);
                assert(game.scene == FIELD && !copied && !filled);
                press(OK);
                assert(game.scene == TALK && !copied);
            }
            if (!instant && tile != PIP) { press(0); press(CLEAR); press(BACK); }
            while (game.scene == TALK) {
                while (game.talk.shown < game.talk.length) press(0);
                if (game.talk.choice) {
                    press(RIGHT); press(LEFT); press(CLEAR); press(BACK);
                }
                press(OK);
            }
            assert(game.scene == FIELD || game.scene == ENDING);
            if (game.scene == FIELD) { press(LEFT); press(DOWN); }
            compare();
        }
    }
    char script[256];
    memset(script, 'W', 255);
    memcpy(script + 200, "\nTwo\nThree\nFour", 15);
    script[255] = '\0';
    start();
    new_game();
    introduction();
    begin_text(script);
    paint();
    while (game.talk.shown < game.talk.length) press(0);
    compare();
    puts("ok: eight rooms, three echoes, final reveal, shoal board, spring, chimes, chests, resume and long text");
}

static void combat(void) {
    for (int pattern = 0; pattern < PATTERNS; ++pattern) {
        start();
        new_game();
        game.settings = INSTANT;
        battle_start(pattern % KEEPERS);
        paint();
        press(RIGHT); press(OK); press(DOWN); press(BACK);
        press(RIGHT); press(OK); press(DOWN); press(UP); press(BACK);
        press(LEFT); press(LEFT); press(OK);
        assert(game.scene == STRIKE);
        for (int i = 0; i < 40; ++i) press(0);
        press(OK);
        assert(game.scene == RESPONSE);
        soul_begin();
        Soul *s = &game.battle.soul;
        s->pattern = pattern;
        /* Overlap the soul and pack both edges. Remove one entry so that
           the former last shot gets a new index on the next frame. */
        s->count = SHOT_LIMIT;
        for (int i = 0; i < SHOT_LIMIT; ++i)
            s->shots[i] = (Shot){3 + 7*i, i % 2 ? 3 : ARENA_H - 4, 0, i % 2 ? 2 : -2};
        s->shots[0].dx = -1;
        s->shots[1] = s->shots[2] = (Shot){s->x, s->y, 1, 1};
        paint();
        press(0); press(CLEAR); press(BACK);
        assert(game.scene == DODGE && s->guard && s->count == SHOT_LIMIT - 1);
        while (game.scene == DODGE) press(s->tick & 32 ? RIGHT | UP : LEFT | DOWN);
        if (game.scene == FALLEN) { press(DOWN); press(UP); press(OK); }
        assert(game.scene == COMMAND);
        compare();
    }
    printf("ok: strike stripes, seven patterns, 24 shots, guard and compaction; %u cold paints matched\n", checked);
}

/* Phase 4: the field draws the sprite for the current facing and walk
   frame. Only opaque pixels are compared: the terrain behind the
   transparent corners is room art, not a fixed colour. */
static void hero(unsigned x, unsigned y, const char *rows) {
    for (unsigned dy = 0; dy < 16; ++dy) {
        for (unsigned dx = 0; dx < 16; ++dx) {
            char expected = *rows++;
            if (expected != '.')
                assert(lcd[(y + dy) * GFX_LCD_WIDTH + x + dx] == expected);
        }
    }
    assert(!*rows);
}

static void faces(void) {
    /* [direction][frame]: south idle is the original HERO sprite. */
    static const char *const frames[4][2] = {
    { /* W idle */
".....AAAA......." "...AAIJKKAA....." "..AIIOOOOOOA...." "..AJOLLLLLMA...." ".AJLMAAAAAAMA..."
        "..AOLABBBMMAAA.." "..ALLABHBMMABA.." "..AMLABIIMMABA.." "...AMMAAAAAAM.A." "AJ.ALKKJJIJOOA.."
        "AIAAMMLLOLLLOKA." "AHIAMACTATCAMLOA" "AJA.AADTGTDA.AMA" ".A..ACEFTFECA.A." "...AABAAAABA...."
        "....AA...AA....."
, /* W walk */
".....AAAA......." "...AAIJKKAA....." "..AIIOOOOOOA...." "..AJOLLLLLMA...." ".AJLMAAAAAAMA..."
        "..AOLABBBMMAAA.." "..ALLABHBMMABA.." "..AMLABIIMMABA.." "...AMMAAAAAAM.A." "AJ.ALKKJJIJOOA.."
        "AIAAMMLLOLLLOKA." "AHIAMACTATCAMLOA" "AJA.AADTGTDA.AMA" ".A..ACEFTFECA.A." ".AABAAAAAAAABA.."
        "..AA.......AA..."
      },
    { /* E idle */
".......AAAA....." ".....AAKKJIAA..." "....AOOOOOOIIA.." "....AMLLLLLOJA.." "...AMAAAAAAMLJA."
        "..AAAMMBBBALOA.." "..ABAMMBHBALLA.." "..ABAMMIIBALMA.." ".A.MAAAAAAMMA..." "..AOOJIJJKKLA.JA"
        ".AKOLLLOLLMMAAIA" "AOLMACTATCAMAIHA" "AMA.ADTGTDAA.AJA" ".A.ACEFTFECA..A." "...AABAAAABA...."
        "....AA...AA....."
, /* E walk */
".......AAAA....." ".....AAKKJIAA..." "....AOOOOOOIIA.." "....AMLLLLLOJA.." "...AMAAAAAAMLJA."
        "..AAAMMBBBALOA.." "..ABAMMBHBALLA.." "..ABAMMIIBALMA.." ".A.MAAAAAAMMA..." "..AOOJIJJKKLA.JA"
        ".AKOLLLOLLMMAAIA" "AOLMACTATCAMAIHA" "AMA.ADTGTDAA.AJA" ".A.ACEFTFECA..A." ".AABAAAAAAAABA.."
        "..AA.......AA..."
      },
    { /* N idle */
"......AAAA......" "....AAIJKKAA...." "...AIIOOOOOOA..." "...AJOLLLLLMA..." "..AJLMAAAAAAMA.."
        "..AOLAMMMMMAAA.." "..ALLAMMMMMABA.." "..AMLAMMMMMABA.." "...AMMAAAAAAM.A." "..AOOJIJJKKLA.JA"
        ".AKOLLLOLLMMAAIA" "AOLMACTTTCAMAIHA" "AMA.ADDDDDAA.AJA" ".A.ACEFTFECA..A." "...AABAAAABA...."
        "....AA...AA....."
, /* N walk */
"......AAAA......" "....AAIJKKAA...." "...AIIOOOOOOA..." "...AJOLLLLLMA..." "..AJLMAAAAAAMA.."
        "..AOLAMMMMMAAA.." "..ALLAMMMMMABA.." "..AMLAMMMMMABA.." "...AMMAAAAAAM.A." "..AOOJIJJKKLA.JA"
        ".AKOLLLOLLMMAAIA" "AOLMACTTTCAMAIHA" "AMA.ADDDDDAA.AJA" ".A.ACEFTFECA..A." ".AABAAAAAAAABA.."
        "..AA.......AA..."
      },
    { /* S idle */
"......AAAA......" "....AAIJKKAA...." "...AIIOOOOOOA..." "...AJOLLLLLMA..." "..AJLMAAAAAAMA.."
        "..AOLABBBBBAAA.." "..ALLABHBBHABA.." "..AMLABIIBIABA.." "...AMMAAAAAAM.A." "..AOOJIJJKKLA.JA"
        ".AKOLLLOLLMMAAIA" "AOLMACTATCAMAIHA" "AMA.ADTGTDAA.AJA" ".A.ACEFTFECA..A." "...AABAAAABA...."
        "....AA...AA....."
, /* S walk */
"......AAAA......" "....AAIJKKAA...." "...AIIOOOOOOA..." "...AJOLLLLLMA..." "..AJLMAAAAAAMA.."
        "..AOLABBBBBAAA.." "..ALLABHBBHABA.." "..AMLABIIBIABA.." "...AMMAAAAAAM.A." "..AOOJIJJKKLA.JA"
        ".AKOLLLOLLMMAAIA" "AOLMACTATCAMAIHA" "AMA.ADTGTDAA.AJA" ".A.ACEFTFECA..A." ".AABAAAAAAAABA.."
        "..AA.......AA..."
      },
    };
    start();
    new_game();
    for (unsigned d = 0; d < 4; ++d) {
        for (unsigned w = 0; w < 8; ++w) {
            game.facing = (uint8_t)d;
            game.walk = (uint8_t)w;
            game.redraw = FULL;
            paint();
            hero(game.p.x + 24, game.p.y + 27, frames[d][(w >> 2) & 1]);
        }
    }
    render_shutdown();
    puts("ok: four-direction hero on the field across all walk frames");
}

/* Phase 8: the three fragments on the real renderer and the fifth
   ending. compare() tears the session down, so each segment re-opens
   with start() and ends with its own compare(). */
static void echo_beach(void) {
    /* The fragment glyph is drawn at the standard feature origin:
       (TILE_X + 32, TILE_Y + 40). Wreck Beach (5,6) puts it at
       (112,136): gold frame, sun star and ink fill while it waits. */
    enum { GX = 112, GY = 136 };
    start();
    near_tile(BEACH, MEMORY); /* approach from above, facing unchanged */
    game.settings = INSTANT;
    paint();
    assert(lcd[(GY + 1) * GFX_LCD_WIDTH + (GX + 1)] == GOLD);  /* frame */
    assert(lcd[(GY + 8) * GFX_LCD_WIDTH + (GX + 8)] == SUN);   /* star */
    assert(lcd[(GY + 4) * GFX_LCD_WIDTH + (GX + 4)] == INK);   /* fill */
    assert(box_count(SUN, 10, 225, 120, 233) > 40);            /* 2nd: Memory */
    assert(!game.p.progress);

    /* First interaction grants the Keel echo exactly once. */
    press(OK);
    assert(game.scene == TALK && (game.p.progress & MEMORY_KEEL));
    while (game.talk.shown < game.talk.length) press(0);
    press(OK);
    assert(game.scene == FIELD && (game.p.progress & MEMORY_KEEL));

    /* Re-interaction re-reads and grants nothing new. */
    paint();
    press(OK);
    assert(game.scene == TALK && (game.p.progress & MEMORY_KEEL));
    while (game.talk.shown < game.talk.length) press(0);
    press(OK);
    assert(game.scene == FIELD && (game.p.progress & MEMORY_KEEL));

    /* Collected: the glyph goes dim (night fill, denim frame, haze
       star) — collected never looks available. */
    paint();
    assert(lcd[(GY + 1) * GFX_LCD_WIDTH + (GX + 1)] == NIGHT);
    assert(lcd[(GY + 3) * GFX_LCD_WIDTH + (GX + 3)] == DENIM);
    assert(lcd[(GY + 8) * GFX_LCD_WIDTH + (GX + 8)] == HAZE);
    assert(lcd[(GY + 4) * GFX_LCD_WIDTH + (GX + 4)] == NIGHT);
    assert(box_count(SUN, 10, 225, 120, 233) > 40);            /* prompt */
    compare();
}

/* The Journal reads the live byte: Keel found, the other two missing,
   the four-cache total untouched at 0/4. */
static void echo_journal(void) {
    start();
    new_game();
    game.settings = INSTANT;
    game.p.progress = MEMORY_KEEL;
    paint();
    press(CLEAR);
    press(DOWN); /* pause row 2: Map */
    press(OK);
    assert(game.scene == ATLAS);
    press(OK);   /* field journal */
    assert(game.scene == JOURNAL);
    paint();
    assert(box_count(MINT, 231, 165, 281, 172) > 20);     /* Keel found */
    assert(box_count(WINE, 200, 179, 250, 186) > 20);     /* Lantern missing */
    assert(box_count(WINE, 231, 186, 281, 193) > 20);     /* Dawn missing */
    assert(box_count(IVORY, 247, 158, 271, 165) > 15);    /* 1/3 */
    assert(box_count(IVORY, 104, 98, 132, 106) > 15);     /* caches 0/4 */
    press(BACK);
    assert(game.scene == ATLAS);
    press(BACK);
    assert(game.scene == PAUSED && game.row == 1);
    press(UP); press(OK);
    assert(game.scene == FIELD);
    compare();
}

/* Lamplow (8,2) and Ink Grotto (4,2): same glyph scheme. near_tile
   restarts the game, so each fragment is proven on its own run. */
static void echo_others(void) {
    start();
    near_tile(QUAY, MEMORY);
    game.settings = INSTANT;
    paint();
    assert(lcd[73 * GFX_LCD_WIDTH + 161] == GOLD);        /* undiscovered */
    assert(lcd[80 * GFX_LCD_WIDTH + 168] == SUN);
    press(OK);
    while (game.talk.shown < game.talk.length) press(0);
    press(OK);
    assert(game.scene == FIELD && (game.p.progress & MEMORY_LANTERN));
    paint();
    assert(lcd[73 * GFX_LCD_WIDTH + 161] == NIGHT);       /* collected */
    assert(lcd[80 * GFX_LCD_WIDTH + 168] == HAZE);

    near_tile(GROTTO, MEMORY);
    game.settings = INSTANT;
    paint();
    assert(lcd[73 * GFX_LCD_WIDTH + 97] == GOLD);
    assert(lcd[80 * GFX_LCD_WIDTH + 104] == SUN);
    press(OK);
    while (game.talk.shown < game.talk.length) press(0);
    press(OK);
    assert(game.scene == FIELD && (game.p.progress & MEMORY_DAWN));
    paint();
    assert(lcd[73 * GFX_LCD_WIDTH + 97] == NIGHT);
    assert(lcd[80 * GFX_LCD_WIDTH + 104] == HAZE);
    compare();
}

/* The fifth ending decision through the real TALK interaction, the
   failed-store retry, and the six-row gallery (navigation, wrap,
   locks, and REMEMBRANCE live vs archived). */
static void echo_endings(void) {
    start();
    new_game();
    game.p.cleared = ALL_KEEPERS;
    game.p.spared = ALL_KEEPERS;
    game.p.tune = 3;
    game.p.progress = MEMORY_FLAGS;
    #define FINAL_RING(stay, want) do {                                      \
        game.talk.page = "x";                                               \
        game.talk.length = 1;                                               \
        game.talk.shown = 1;                                                \
        game.talk.choice = FINAL;                                           \
        game.talk.speaker = "Tide Bell";                                    \
        game.talk.face = CHIME;                                             \
        game.row = (stay) ? 1 : 0;                                          \
        game.scene = TALK;                                                  \
        press(OK);                                                          \
        assert(game.scene == ENDING && game.end_origin == END_LIVE);       \
        assert(game.ending == (want));                                      \
    } while (0)
    FINAL_RING(true, WATCH);          /* Stay always watches */
    FINAL_RING(false, REMEMBRANCE);   /* all three echoes, all spared */

    /* Without the echoes the old peaceful path still ends in CHORUS. */
    game.p.progress = 0;
    FINAL_RING(false, CHORUS);

    /* A live ending whose store failed (the stub always fails here)
       retries in place on BACK and only CLEAR leaves. */
    game.p.progress = MEMORY_FLAGS;
    FINAL_RING(false, REMEMBRANCE);
    assert(!game.end_stored);
    paint();
    /* Live: the failed-store band says so on every paint. */
    assert(box_count(PEACH, 48, 193, 272, 202) > 10);
    press(BACK); /* retry: the stub fails again, screen stays */
    assert(game.scene == ENDING && !game.end_stored);
    press(CLEAR); /* leave without claiming the ending was stored */
    assert(game.scene == TITLE);

    /* --- Seven gallery rows: navigation, wrap, locks, and row 5. --- */
    game.scene = GALLERY;
    game.row = 4;
    game.archive_status = ARCHIVE_READY;
    game.archive_mask = BIT(REMEMBRANCE);
    game.notice = 0;
    game.redraw = FULL;
    paint();
    /* The fifth row is selected: its label draws in INK on the sun
       bar, while the locked rows stay HAZE. */
    assert(box_count(INK, 82, 126, 250, 135) > 20);       /* REMEMBRANCE */
    assert(box_count(HAZE, 82, 75, 250, 84) > 20);        /* ECHO locked */
    assert(box_count(HAZE, 82, 109, 250, 118) > 20);      /* WATCH locked */
    press(DOWN); /* 4 -> 5, the sixth row added in Phase 11 */
    assert(game.scene == GALLERY && game.row == 5);
    press(DOWN); /* 5 -> 6, the seventh row added in Phase 14 */
    assert(game.row == 6);
    press(DOWN); /* wrap 6 -> 0 */
    assert(game.row == 0);
    press(UP);   /* wrap 0 -> 6 */
    assert(game.row == 6);
    press(UP);   /* 6 -> 5 */
    assert(game.row == 5);
    press(UP);   /* 5 -> 4 */
    assert(game.row == 4);
    assert(box_count(SUN, 61, 122, 259, 137) > 2000);     /* selected */
    press(OK);
    assert(game.scene == ENDING && game.ending == REMEMBRANCE);
    assert(game.end_origin == END_GALLERY);
    /* Archived: strictly the neutral note — no live failure band, and
       the archive caption (not the live voices count) fills the row. */
    paint();
    assert(box_count(PEACH, 48, 193, 272, 202) == 0);
    int aw = (int)gfx_GetStringWidth("From the archive");
    assert(box_count(LILAC, 184 + aw - 22, 171, 184 + aw, 179) > 3);
    press(BACK);
    assert(game.scene == GALLERY && game.row == 4);

    /* A locked row 5 explains itself instead of opening. The label
       reads HAZE while unselected (the selected style would win), so
       park the cursor on row 1 for the probe, then walk down. */
    game.archive_mask = 0;
    game.row = 0;
    game.redraw = FULL;
    paint();
    assert(box_count(HAZE, 82, 126, 250, 135) > 20);      /* not discovered */
    press(DOWN); press(DOWN); press(DOWN); press(DOWN);
    assert(game.row == 4);
    press(OK);
    assert(game.scene == GALLERY && game.notice);
    assert(box_count(PEACH, 60, 179, 260, 187) > 30);
    compare();
}

static void echoes_view(void) {
    echo_beach();
    echo_journal();
    echo_others();
    echo_endings();
    puts("ok: fragment appearances, live journal echoes, live and archived REMEMBRANCE, seven rows");
}

/* Phase 9: the three Tide labels inside the existing Options panel,
   the two-line help band, and the incremental row repaints. Every
   recorded frame is replayed as a cold paint by compare(), so each
   selector step must render identically from a full redraw. */
static void tide_options_view(void) {
    start();
    press(0); /* boot to the title */
    press(DOWN); press(DOWN); press(OK);
    assert(game.scene == OPTIONS && !game.row);

    /* Help band: two MINT lines inside rect(33,172,254,22). Nothing
       else on this page uses MINT, so every MINT pixel is help text. */
    unsigned help = 0;
    for (unsigned y = 0; y < GFX_LCD_HEIGHT; ++y)
        for (unsigned x = 0; x < GFX_LCD_WIDTH; ++x)
            if (lcd[y * GFX_LCD_WIDTH + x] == MINT) {
                assert(x >= 33 && x < 287 && y >= 172 && y < 194);
                ++help;
            }
    assert(help > 60);
    assert(gfx_GetStringWidth("Standard: normal. Gentle: easier.") <= 254);
    assert(gfx_GetStringWidth("Tempest: faster, shorter guard.") <= 254);
    /* The labels stay inside the row's text column (x+22 .. x+w-1). */
    assert(gfx_GetStringWidth("Tide: standard") <= 174);
    assert(gfx_GetStringWidth("Tide: gentle") <= 174);
    assert(gfx_GetStringWidth("Tide: tempest") <= 174);

    press(DOWN); /* select the Tide row */
    assert(game.row == 1);
    assert(box_count(INK, 84, 112, 258, 119) > 20);      /* label text */
    assert(box_count(INK, 258, 106, 280, 126) == 0);     /* no overflow */
    uint8_t std[PIXELS];
    memcpy(std, lcd, PIXELS);

    press(OK); /* Standard -> Gentle, repainted at once */
    assert(game.settings == GENTLE);
    assert(box_count(INK, 84, 112, 258, 119) > 20);
    uint8_t gent[PIXELS];
    memcpy(gent, lcd, PIXELS);
    assert(memcmp(std, gent, PIXELS));

    press(OK); /* Gentle -> Tempest */
    assert(game.settings == TEMPEST);
    assert(box_count(INK, 84, 112, 258, 119) > 20);
    uint8_t temp[PIXELS];
    memcpy(temp, lcd, PIXELS);
    assert(memcmp(gent, temp, PIXELS) && memcmp(std, temp, PIXELS));

    press(OK); /* wrap: Tempest -> Standard is pixel-identical */
    assert(game.settings == 0 && !memcmp(std, lcd, PIXELS));

    /* Moving away from the row and back shows the same mode. */
    press(UP); press(DOWN);
    assert(game.row == 1 && !memcmp(std, lcd, PIXELS));

    /* The Text row toggles without touching the Tide label. */
    press(UP);
    press(OK);
    assert(game.settings == INSTANT);
    press(DOWN);
    assert(game.row == 1 && game.settings == INSTANT);
    for (unsigned y = 106; y < 126; ++y)
        for (unsigned x = 62; x < 258; ++x)
            assert(lcd[y * GFX_LCD_WIDTH + x] == std[y * GFX_LCD_WIDTH + x]);

    /* No idle redraws: a keyless tick paints nothing. */
    unsigned frames = count;
    press(0);
    assert(count == frames);

    press(BACK);
    assert(game.scene == TITLE);
    compare();
    puts("ok: three Tide labels, two-line help band, immediate repaints, no idle draws");
}


/* Phase 10: Tideglass in the two charm surfaces. Three help states,
   the exact labels inside their boxes, the Journal name in gold with
   every neighbouring row intact, and no idle repaints. */
static void charm_view(void) {
    start();
    press(0); /* boot to the title */
    new_game();

    /* A fresh game: nothing unlocked, nothing to switch. */
    paint();
    press(CLEAR); press(DOWN); press(DOWN); press(DOWN);
    assert(game.scene == PAUSED && game.row == 3);
    int lw = (int)gfx_GetStringWidth("No charm");
    assert(lw == 59 && box_count(INK, 82, 129, 82 + lw, 137) > 20);
    int hw = (int)gfx_GetStringWidth("Find a charm to equip it.");
    assert(hw <= 242);
    assert(box_count(LILAC, 160 - hw / 2, 187, 160 - hw / 2 + hw, 195) > 40);
    unsigned frames = count;
    press(0);
    assert(count == frames); /* no idle redraw */

    /* Shell and Lens unlocked, Tideglass still Echo-locked: the hint
       names the Echo requirement inside the 242-pixel hint band. */
    press(BACK);
    assert(game.scene == FIELD);
    game.p.letter = DELIVERED;
    game.p.progress = BIT(GROTTO);
    game.p.charm = SHELL;
    game.redraw = FULL;
    paint();
    press(CLEAR); press(DOWN); press(DOWN); press(DOWN);
    assert(game.scene == PAUSED && game.row == 3);
    lw = (int)gfx_GetStringWidth("Shell  -1 damage");
    assert(box_count(INK, 82, 129, 82 + lw, 137) > 20);
    hw = (int)gfx_GetStringWidth("Echoes make Tideglass. 2nd: switch");
    assert(hw <= 242);
    assert(box_count(LILAC, 160 - hw / 2, 187, 160 - hw / 2 + hw, 195) > 40);
    assert(box_count(LILAC, 160 - hw / 2 - 20, 187, 160 - hw / 2, 195) == 0);
    assert(box_count(LILAC, 160 - hw / 2 + hw, 187, 160 - hw / 2 + hw + 20, 195) == 0);

    /* All three Echoes: Tideglass equips, the label fits its box and
       the help reads as plain switching again. */
    press(BACK);
    game.p.progress = (uint8_t)(BIT(GROTTO) | MEMORY_FLAGS);
    game.p.charm = TIDEGLASS;
    game.redraw = FULL;
    paint();
    press(CLEAR); press(DOWN); press(DOWN); press(DOWN);
    assert(game.scene == PAUSED && game.row == 3);
    lw = (int)gfx_GetStringWidth("Tideglass  +1 atk, -1 dmg");
    assert(lw <= 177); /* text column x82 .. border x259 */
    assert(box_count(INK, 82, 129, 82 + lw, 137) > 30);
    assert(box_count(INK, 82 + lw, 129, 259, 137) == 0);
    assert(box_count(INK, 260, 123, 281, 143) == 0);
    hw = (int)gfx_GetStringWidth("2nd: switch charm");
    assert(box_count(LILAC, 160 - hw / 2, 187, 160 - hw / 2 + hw, 195) > 40);
    frames = count;
    press(0);
    assert(count == frames);

    /* Field Journal: the equipped name in gold, every neighbour row
       still where the journal group left it. */
    press(BACK);
    press(CLEAR); press(DOWN); press(OK); press(OK);
    assert(game.scene == JOURNAL);
    int tw = (int)gfx_GetStringWidth("Tideglass");
    assert(box_count(GOLD, 104, 168, 104 + tw, 176) > 30);
    assert(box_count(GOLD, 104 + tw, 168, 196, 176) == 0);
    assert(box_count(SUN, 70, 15, 250, 32) > 40);     /* FIELD JOURNAL */
    assert(box_count(MINT, 104, 148, 170, 156) > 20); /* Shell unlocked */
    assert(box_count(MINT, 104, 158, 170, 166) > 20); /* Lens unlocked */
    assert(box_count(MINT, 104, 128, 170, 136) > 20); /* Grotto found */
    assert(box_count(WINE, 104, 108, 170, 116) > 20); /* Beach missing */
    press(BACK);
    assert(game.scene == ATLAS);
    press(BACK);
    assert(game.scene == PAUSED && game.row == 1);
    press(UP); press(OK);
    assert(game.scene == FIELD);
    compare();
    puts("ok: Tideglass pause label, three help states, journal name in gold, no escape, no idle draws");
}

/* Phase 11: the sixth ending through the real renderer, grown in
   Phase 14 to the seventh row. The title's Endings n/7 label (and
   n/a), seven gallery rows with Tidelight last, wrap at both ends,
   locked styling that refuses to open, the same neutral art live and
   archived, and every incremental step matching a cold repaint. */
static void daybreak_view(void) {
    unsigned w, dx, dw, d6, d4;
    int aw, vw;

    start();
    press(0); /* boot -> title */
    /* The archive stub always reports empty: seed the fields the
       renderer actually reads, as the game does after archive_load. */
    game.archive_status = ARCHIVE_READY;
    game.archive_mask = ARCHIVE_VALID_MASK;
    game.redraw = FULL;
    paint();

    /* The Endings label counts the seven valid bits. */
    w = gfx_GetStringWidth("Endings7/7");
    assert(box_count(IVORY, 199, 195, 199 + (int)w, 203) > 30);
    dx = 199 + gfx_GetStringWidth("Endings");
    dw = gfx_GetStringWidth("7");
    d6 = box_count(IVORY, dx, 195, dx + dw, 203);
    assert(d6 > 0);

    /* A 10.2 record counts four of seven; a damaged archive reads n/a
       with no count digit at all. */
    game.archive_mask = 0x0f;
    game.redraw = FULL;
    paint();
    d4 = box_count(IVORY, dx, 195, dx + dw, 203);
    assert(d4 > 0 && d4 != d6);
    game.archive_status = ARCHIVE_DAMAGED;
    game.redraw = FULL;
    paint();
    /* The count slot holds a space in "n/a": no digit is there. */
    assert(box_count(IVORY, dx, 195, dx + gfx_GetStringWidth(" "), 203) == 0);
    assert(box_count(IVORY, 199, 195,
                     199 + gfx_GetStringWidth("Endings n/a"), 203) > 30);

    /* Back to all seven unlocked, then into the gallery. */
    game.archive_status = ARCHIVE_READY;
    game.archive_mask = ARCHIVE_VALID_MASK;
    game.redraw = FULL;
    paint();
    press(DOWN); press(DOWN); press(DOWN); press(DOWN); press(DOWN);
    assert(game.row == GALLERY_ROW);
    press(OK);
    assert(game.scene == GALLERY && game.row == 0);
    assert(box_count(SUN, 90, 15, 230, 32) > 40);        /* ENDINGS heading */
    assert(box_count(DENIM, 36, 44, 284, 45) == 248);    /* panel border */
    assert(box_count(FOAM, 8, 224, 312, 232) > 40);      /* gallery footer */

    /* Seven rows: the six older labels and Tidelight last, the first
       selected and every other one unlocked. */
    assert(box_count(SUN, 61, 54, 259, 69) > 2000);      /* row 1 selected */
    assert(box_count(INK, 82, 58, 250, 67) > 20);        /* CHORUS */
    assert(box_count(IVORY, 82, 75, 250, 84) > 20);      /* ECHO */
    assert(box_count(IVORY, 82, 92, 250, 101) > 20);     /* SILENCE */
    assert(box_count(IVORY, 82, 109, 250, 118) > 20);    /* NIGHT WATCH */
    assert(box_count(IVORY, 82, 126, 250, 135) > 20);    /* REMEMBRANCE */
    assert(box_count(IVORY, 82, 143, 250, 152) > 20);    /* DAYBREAK row 5 */
    assert(box_count(IVORY, 82, 160, 250, 169) > 20);    /* TIDELIGHT row 6 */

    /* The cursor walks onto Daybreak's row and lights it, then the
       seventh row, and wraps at both ends of the seven-row list. */
    press(DOWN); press(DOWN); press(DOWN); press(DOWN); press(DOWN);
    assert(game.row == 5);
    assert(box_count(SUN, 61, 139, 259, 154) > 2000);    /* selected bar */
    assert(box_count(INK, 82, 143, 250, 152) > 20);      /* its label */
    press(DOWN);
    assert(game.row == 6); /* 5 -> 6, the seventh row */
    press(DOWN);
    assert(game.row == 0); /* wrap 6 -> 0 */
    press(UP);
    assert(game.row == 6); /* wrap 0 -> 6 */
    press(UP);
    assert(game.row == 5); /* 6 -> 5 */

    /* Even with a delivered letter in the live Player, the archived
       view opens strictly neutral on Daybreak's row 5. */
    game.p.letter = DELIVERED;
    game.p.spared = ALL_KEEPERS;
    press(OK);
    assert(game.scene == ENDING && game.ending == DAYBREAK &&
           game.end_origin == END_GALLERY && game.gallery_row == 5);
    paint();
    assert(box_count(GOLD, 247, 98, 271, 120) > 100);    /* the dawn sun */
    assert(box_count(SURF, 180, 142, 294, 144) > 60);    /* the water */
    assert(box_count(SUN, 180, 151, 300, 161) > 10);     /* the caption */
    aw = (int)gfx_GetStringWidth("From the archive");
    assert(box_count(LILAC, 184 + aw - 22, 171, 184 + aw, 179) > 3);
    assert(box_count(PEACH, 48, 193, 272, 202) == 0);    /* no live band */
    press(BACK);
    assert(game.scene == GALLERY && game.row == 5);

    /* The live view keeps the very same art and swaps only the
       caption: the live voices count, never the archive note. */
    game.scene = ENDING;
    game.row = 0;
    game.ending = DAYBREAK;
    game.end_origin = END_LIVE;
    game.end_stored = true;
    game.redraw = FULL;
    paint();
    assert(box_count(GOLD, 247, 98, 271, 120) > 100);
    assert(box_count(SURF, 180, 142, 294, 144) > 60);
    assert(box_count(SUN, 180, 151, 300, 161) > 10);
    vw = (int)gfx_GetStringWidth("Voices: 5");
    assert(box_count(LILAC, 184, 171, 184 + vw, 179) > 3);
    assert(box_count(LILAC, 184 + aw - 22, 171, 184 + aw, 179) == 0);
    assert(box_count(PEACH, 48, 193, 272, 202) == 0);
    press(BACK); /* live and stored -> title */
    assert(game.scene == TITLE);

    /* A locked Daybreak row reads as dim and refuses to open. */
    game.row = GALLERY_ROW;
    game.archive_mask = (uint8_t)(ARCHIVE_VALID_MASK & ~BIT(DAYBREAK));
    game.redraw = FULL;
    paint();
    press(OK);
    assert(game.scene == GALLERY && game.row == 0);
    assert(box_count(HAZE, 82, 143, 250, 152) > 20);     /* locked label */
    press(DOWN); press(DOWN); press(DOWN); press(DOWN); press(DOWN);
    assert(game.row == 5);
    press(OK);
    assert(game.scene == GALLERY && game.notice &&
           !strcmp(game.notice, "Not yet discovered"));
    assert(box_count(PEACH, 60, 179, 260, 187) > 30);    /* notice band */

    /* An archive error announces itself on entry and clears the same
       way: back to the title, repair, re-enter. */
    press(BACK);
    assert(game.scene == TITLE && game.row == GALLERY_ROW);
    game.archive_status = ARCHIVE_DAMAGED;
    game.redraw = FULL;
    paint();
    press(OK);
    assert(game.scene == GALLERY && game.notice &&
           !strcmp(game.notice, "Archive damaged"));
    assert(box_count(PEACH, 60, 179, 260, 187) > 30);
    press(BACK);
    assert(game.scene == TITLE && game.row == GALLERY_ROW);
    game.archive_status = ARCHIVE_READY;
    game.archive_mask = ARCHIVE_VALID_MASK;
    game.redraw = FULL;
    paint();
    press(OK);
    assert(game.scene == GALLERY && !game.notice);
    assert(box_count(PEACH, 60, 179, 260, 187) == 0);
    press(BACK);
    assert(game.scene == TITLE && game.row == GALLERY_ROW);

    compare();
    game_init();
    puts("ok: Endings n/7 and n/a, seven rows, row select and wrap, locked Daybreak, same art live and archived, incremental frames");
}

/* Phase 14: the seven-row gallery and the seventh ending's screen
   through the real renderer - the measured label, every row readable,
   the selection geometry, the notices, the read-only archived view
   returning to its exact row, and the seventh ending's title, lines,
   art and captions in both views with no live data leaking. */
static void tidelight_gallery(void) {
    unsigned w, dx, dw, d7;
    int tw;
    Player before;

    start();
    press(0); /* boot -> title */
    /* The archive stub always reports empty: seed the fields the
       renderer actually reads, as the game does after archive_load. */
    game.archive_status = ARCHIVE_READY;
    game.archive_mask = ARCHIVE_VALID_MASK;
    game.redraw = FULL;
    paint();

    /* The Endings label counts the seven valid bits, measured with
       the real font rather than assumed. */
    w = gfx_GetStringWidth("Endings7/7");
    assert(box_count(IVORY, 199, 195, 199 + (int)w, 203) > 30);
    dx = 199 + gfx_GetStringWidth("Endings");
    dw = gfx_GetStringWidth("7");
    d7 = box_count(IVORY, dx, 195, dx + dw, 203);
    assert(d7 > 0);

    /* A damaged archive reads n/a with no count digit at all. */
    game.archive_status = ARCHIVE_DAMAGED;
    game.redraw = FULL;
    paint();
    assert(box_count(IVORY, dx, 195, dx + gfx_GetStringWidth(" "), 203) == 0);
    assert(box_count(IVORY, 199, 195,
                     199 + (int)gfx_GetStringWidth("Endings n/a"), 203) > 30);
    game.archive_status = ARCHIVE_READY;
    game.redraw = FULL;
    paint();

    /* Enter the gallery from the Endings row of the title. */
    press(DOWN); press(DOWN); press(DOWN); press(DOWN); press(DOWN);
    assert(game.row == GALLERY_ROW);
    press(OK);
    assert(game.scene == GALLERY && game.row == 0);

    /* All seven labels draw at y+4 of their rows: the six older names
       and TIDELIGHT last, the first row selected in INK on the sun
       bar. */
    assert(box_count(INK, 82, 58, 250, 67) > 20);         /* CHORUS */
    assert(box_count(IVORY, 82, 75, 250, 84) > 20);       /* ECHO */
    assert(box_count(IVORY, 82, 92, 250, 101) > 20);      /* SILENCE */
    assert(box_count(IVORY, 82, 109, 250, 118) > 20);     /* NIGHT WATCH */
    assert(box_count(IVORY, 82, 126, 250, 135) > 20);     /* REMEMBRANCE */
    assert(box_count(IVORY, 82, 143, 250, 152) > 20);     /* DAYBREAK */
    assert(box_count(IVORY, 82, 160, 250, 169) > 20);     /* TIDELIGHT */
    /* The seventh label fits inside the panel: measured, not
       guessed. */
    tw = (int)gfx_GetStringWidth("TIDELIGHT");
    assert(tw > 0 && 82 + tw < 259);

    /* The cursor walks onto row 6 and lights it: a 15-pixel fill
       inside the row, the gold bar one clear pixel above the frame
       band, and the notice band untouched. */
    press(DOWN); press(DOWN); press(DOWN); press(DOWN); press(DOWN);
    assert(game.row == 5);
    press(DOWN);
    assert(game.row == 6);
    assert(box_count(SUN, 61, 156, 259, 171) > 2000);     /* its fill */
    assert(box_count(GOLD, 60, 171, 260, 172) > 100);     /* its bar */
    assert(box_count(PEACH, 60, 156, 260, 178) == 0);     /* no notice */

    /* Row 5's selection never reaches row 6's first line. */
    press(UP);
    assert(game.row == 5);
    assert(box_count(SUN, 61, 156, 259, 158) == 0);

    /* Linear wrap in both directions across the seven rows. */
    press(DOWN); press(DOWN);
    assert(game.row == 0); /* wrap 6 -> 0 */
    press(UP);
    assert(game.row == 6); /* wrap 0 -> 6 */

    /* Open row 6: the read-only archived view, with a live Player
       standing by that the view must never render. */
    game.p.hp = 7;
    game.p.letter = DELIVERED;
    game.p.spared = ALL_KEEPERS;
    before = game.p;
    press(OK);
    assert(game.scene == ENDING && game.ending == TIDELIGHT &&
           game.end_origin == END_GALLERY && game.gallery_row == 6);
    paint();
    {
        int aw = (int)gfx_GetStringWidth("From the archive");
        assert(box_count(LILAC, 184, 171, 184 + aw, 179) > 10);
        assert(box_count(PEACH, 48, 193, 272, 202) == 0); /* no live band */
        assert(box_count(WINE, 205, 9, 265, 15) == 0);    /* no HP meter */
    }
    press(BACK);
    assert(game.scene == GALLERY && game.row == 6);
    assert(!memcmp(&before, &game.p, sizeof before)); /* read-only */

    /* A locked seventh row reads dim and refuses to open. The label
       probes HAZE while unselected (the selected style would win), so
       park the cursor on row 0 for the probe, then walk down. */
    game.archive_mask = (uint8_t)(ARCHIVE_VALID_MASK & ~BIT(TIDELIGHT));
    game.row = 0;
    game.redraw = FULL;
    paint();
    assert(box_count(HAZE, 82, 160, 250, 169) > 20);
    press(DOWN); press(DOWN); press(DOWN); press(DOWN); press(DOWN); press(DOWN);
    assert(game.row == 6);
    press(OK);
    assert(game.scene == GALLERY && game.notice &&
           !strcmp(game.notice, "Not yet discovered"));
    assert(box_count(PEACH, 60, 179, 260, 187) > 30);     /* below rows */

    /* An archive error announces itself on entry and clears the same
       way: back to the title, repair, re-enter. */
    press(BACK);
    assert(game.scene == TITLE && game.row == GALLERY_ROW);
    game.archive_status = ARCHIVE_DAMAGED;
    game.redraw = FULL;
    paint();
    press(OK);
    assert(game.scene == GALLERY && game.notice &&
           !strcmp(game.notice, "Archive damaged"));
    assert(box_count(PEACH, 60, 179, 260, 187) > 30);
    press(BACK);
    assert(game.scene == TITLE && game.row == GALLERY_ROW);
    game.archive_status = ARCHIVE_READY;
    game.archive_mask = ARCHIVE_VALID_MASK;
    game.redraw = FULL;
    paint();
    press(OK);
    assert(game.scene == GALLERY && !game.notice);
    assert(box_count(PEACH, 60, 179, 260, 187) == 0);
    press(BACK);
    assert(game.scene == TITLE && game.row == GALLERY_ROW);

    compare();
    game_init();
    puts("ok: Endings n/7 and n/a, seven labels, row 6 select, wrap, locked Tidelight, notices, read-only return");
}

static void tidelight_view(void) {
    unsigned sea, bird, sun, beam, lila;
    int aw, vw, tw;
    static const uint8_t older[6] = {
        CHORUS, ECHO, SILENCE, WATCH, REMEMBRANCE, DAYBREAK
    };

    start();
    press(0); /* boot -> title */

    /* The archived seventh ending opens strictly neutral. */
    game.archive_status = ARCHIVE_READY;
    game.archive_mask = ARCHIVE_VALID_MASK;
    game.scene = ENDING;
    game.ending = TIDELIGHT;
    game.end_origin = END_GALLERY;
    game.gallery_row = 6;
    game.end_stored = true;
    game.redraw = FULL;
    paint();

    /* Title, opening line and final line, measured with the real
       font: the heading draws at text scale 2, so the half-width is
       the scale-1 measurement. */
    tw = (int)gfx_GetStringWidth("TIDELIGHT");
    assert(tw > 0 && tw < 150);
    assert(box_count(SUN, 160 - tw, 10, 160 + tw + 1, 26) > 100);
    assert(box_count(IVORY, 40, 36, 280, 44) > 60);   /* opening line */
    assert(box_count(FOAM, 40, 53, 280, 61) > 60);    /* final line */

    /* The art: Morrow's glass shore-bird, three reflective pools
       with their light, the sun in the glass water and the bell's
       light beam reaching the shoal. */
    sea = box_count(SEA, 178, 136, 208, 146);
    bird = box_inkless(221, 100, 253, 132);
    sun = box_count(SUN, 268, 94, 292, 103);
    beam = box_count(GOLD, 209, 110, 213, 134);
    assert(sea > 50 && bird > 200 && sun > 80 && beam > 30);
    assert(box_count(SUN, 190, 138, 197, 145) > 2); /* a pool glint */

    /* The archived caption, never a live counter; and no live band,
       no letter art and no HP anywhere on the screen. */
    aw = (int)gfx_GetStringWidth("From the archive");
    lila = box_count(LILAC, 184, 171, 184 + aw, 179);
    assert(lila > 10);
    assert(box_count(PEACH, 48, 193, 272, 202) == 0);
    assert(box_inkless(196, 108, 209, 136) == 0); /* no MOTH/letter */
    assert(box_count(WINE, 205, 9, 265, 15) == 0); /* no HP meter */

    /* With a rich live Player standing by, the archived screen must
       not change a single pixel: no inventory, keepers, letter,
       chimes, difficulty or HP can leak into the archive view. */
    game.p.hp = 7;
    game.p.spared = game.p.cleared = ALL_KEEPERS;
    game.p.progress = (uint8_t)(MEMORY_FLAGS | CACHE_ROOMS | SHOAL_RESONANCE);
    game.p.letter = DELIVERED;
    game.p.tune = 3;
    game.p.charm = TIDEGLASS;
    game.settings = TEMPEST;
    game.redraw = FULL;
    paint();
    assert(box_count(SEA, 178, 136, 208, 146) == sea);
    assert(box_inkless(221, 100, 253, 132) == bird);
    assert(box_count(SUN, 268, 94, 292, 103) == sun);
    assert(box_count(GOLD, 209, 110, 213, 134) == beam);
    assert(box_count(LILAC, 184, 171, 184 + aw, 179) == lila);
    assert(box_count(PEACH, 48, 193, 272, 202) == 0);

    /* The six older endings keep their titles, both lines and their
       signature art, and none of them ever draws the seventh's
       pools. */
    for (uint8_t i = 0; i < 6; ++i) {
        game.ending = older[i];
        game.end_origin = END_GALLERY;
        game.redraw = FULL;
        paint();
        assert(box_count(SUN, 90, 10, 230, 26) > 40);    /* heading */
        assert(box_count(IVORY, 40, 36, 280, 44) > 40);  /* opening */
        assert(box_count(FOAM, 40, 53, 280, 61) > 40);   /* final */
        assert(box_count(SEA, 178, 136, 208, 146) == 0); /* not the 7th */
    }
    game.ending = CHORUS;
    game.redraw = FULL;
    paint();
    assert(box_inkless(222, 110, 254, 142) > 50);        /* the lamp */
    game.ending = DAYBREAK;
    game.redraw = FULL;
    paint();
    assert(box_count(GOLD, 247, 98, 271, 120) > 100);    /* the dawn */

    /* The live view keeps the very same art and swaps only the
       caption: Voices: 6 / 6 instead of the archive note. */
    game.ending = TIDELIGHT;
    game.end_origin = END_LIVE;
    game.end_stored = true;
    game.redraw = FULL;
    paint();
    assert(box_count(SEA, 178, 136, 208, 146) == sea);
    assert(box_inkless(221, 100, 253, 132) == bird);
    assert(box_count(SUN, 268, 94, 292, 103) == sun);
    vw = (int)gfx_GetStringWidth("Voices: 6 / 6");
    assert(box_count(LILAC, 184, 171, 184 + vw, 179) > 10);
    assert(box_count(PEACH, 48, 193, 272, 202) == 0);
    assert(box_count(WINE, 205, 9, 265, 15) == 0);

    compare();
    game_init();
    puts("ok: Tidelight title, two lines, art and captions in both views, no leakage, six older endings intact");
}

/* Phase 12: Glass Shoal on the world map and in the field journal.
   The eighth node sits east of Bell Crown inside the panel, its
   landing is drawn shut until Vesper is resolved and open after, the
   warden's light tracks the optional keeper, and the journal keeps
   six one-line keeper rows with the Echoes block below them. */
static void shoal_map_journal(void) {
    start();
    press(0);
    new_game();
    game.p.cleared = 0;
    game.p.room = SHOAL;
    game.p.x = 100;
    game.p.y = 105;
    game.redraw = FULL;
    paint();
    press(CLEAR);
    assert(game.scene == PAUSED && !game.row);
    press(DOWN);
    press(OK);
    assert(game.scene == ATLAS);

    /* The shoal node: current-room gold fill with its sun rim, the
       crown's own node and label untouched beside it, labels clear. */
    assert(box_count(GOLD, 205, 67, 215, 73) > 50);
    assert(box_count(SUN, 200, 70, 201, 72) > 0);
    assert(box_count(DENIM, 153, 64, 171, 76) > 40);
    assert(box_count(IVORY, 142, 78, 182, 86) > 25);   /* Crown label */
    assert(box_count(SUN, 190, 78, 230, 86) > 25);     /* Shoal label */
    assert(box_count(SUN, 183, 78, 189, 86) == 0);     /* no overlap */

    /* Shut: the crown-to-shoal line in the lock colour, nothing east
       of the node where that exit is sealed. */
    assert(box_count(PEACH, 163, 69, 210, 72) > 25);
    assert(box_count(MINT, 163, 69, 210, 72) == 0);
    assert(box_count(PEACH, 211, 69, 241, 72) == 0);
    assert(box_count(MINT, 211, 69, 241, 72) == 0);

    /* The warden light and the live shoal objective. */
    assert(box_count(WINE, 216, 59, 221, 63) > 4);
    assert(box_count(MINT, 100, 180, 220, 189) > 30);

    /* Vesper resolved: the same line switches to the open colour. */
    game.p.cleared = STORY_KEEPERS;
    game.redraw = FULL;
    paint();
    assert(box_count(MINT, 163, 69, 210, 72) > 25);
    assert(box_count(PEACH, 163, 69, 210, 72) == 0);

    /* The optional keeper's light follows its own three states. */
    game.p.cleared = ALL_KEEPERS;
    game.redraw = FULL;
    paint();
    assert(box_count(SUN, 216, 59, 221, 63) > 4);
    game.p.spared = BIT(MORROW);
    game.redraw = FULL;
    paint();
    assert(box_count(MINT, 216, 59, 221, 63) > 4);

    /* The journal: Morrow's row reads name left, state right, on one
       line, with the Echoes block still below all six rows. */
    press(OK);
    assert(game.scene == JOURNAL);
    assert(box_count(IVORY, 196, 133, 245, 141) > 25);
    assert(box_count(MINT, 248, 133, 281, 141) > 20);
    assert(box_count(IVORY, 248, 133, 281, 141) == 0);
    assert(box_count(IVORY, 196, 142, 281, 157) == 0);
    assert(box_count(LILAC, 196, 158, 244, 165) > 30);
    assert(box_count(IVORY, 247, 158, 271, 165) > 15);

    /* Return through the map to the field, cold and byte-identical. */
    press(CLEAR);
    assert(game.scene == ATLAS);
    press(CLEAR);
    assert(game.scene == PAUSED);
    press(BACK);
    assert(game.scene == FIELD);
    compare();
    puts("ok: shoal node, shut and open landing, warden light, objective, Morrow row");
}

/* Phase 12: Glass Shoal on the field itself - its own theme and
   scenery from the existing primitives, the board, the warden's
   appended portrait, the six-light HUD, the live footer objective,
   both door directions, the battle header, and byte-identical cold
   frames across leave and return. */
static void shoal_view(void) {
    start();
    press(0);
    new_game();
    game.p.cleared = STORY_KEEPERS;
    game.p.room = SHOAL;
    game.p.x = 100;
    game.p.y = 105;
    game.redraw = FULL;
    paint();

    /* Distinct theme: pale floor on an empty tile, lilac seams on
       the exposed edges. */
    assert(box_count(FOAM, 97, 105, 110, 118) > 50);
    assert(box_count(DEEP, 0, 23, 320, 37) > 800);
    assert(box_count(LILAC, 30, 38, 32, 204) > 200);
    assert(box_count(SUN, 32, 39, 288, 40) > 200);

    /* Scenery from the existing primitives: framed water with the
       sea fill and the surf line on its own tiles. */
    assert(box_count(NIGHT, 32, 136, 80, 138) > 40);
    assert(box_count(SEA, 34, 140, 77, 196) > 500);
    assert(box_count(SURF, 34, 197, 77, 200) > 30);

    /* The board sign stands on its tile; the warden's appended
       shore-bird portrait stands on hers, in gold light. */
    assert(box_count(FOAM, 113, 73, 126, 86) < 190);
    assert(box_count(IVORY, 193, 104, 206, 117) > 25);
    assert(box_count(GOLD, 194, 107, 195, 108) > 0);
    assert(box_count(PEACH, 199, 97, 202, 100) > 0);

    /* Header name, footer objective, and the west door's open
       colour from inside the shoal. */
    assert(box_count(IVORY, 22, 8, 110, 17) > 25);
    assert(box_count(IVORY, 60, 225, 277, 234) > 25);
    assert(box_count(MINT, 16, 104, 32, 136) > 40);

    /* The six-light field row: Morrow's dot present, clear of the
       health meter. */
    assert(box_count(DENIM, 177, 9, 182, 14) > 8);
    assert(box_count(DENIM, 182, 9, 184, 14) == 0);

    /* No idle redraw. */
    unsigned frames = count;
    press(0);
    assert(count == frames);

    /* Walk out west into Bell Crown; the crossing is free from
       inside the shoal. */
    game.p.x = 10;
    game.p.y = 80;
    game.facing = WEST;
    game.redraw = FULL;
    paint();
    for (int i = 0; i < 8 && game.p.room == SHOAL; ++i)
        press(LEFT);
    assert(game.p.room == CROWN);
    paint();

    /* The crown landing shows its open colour with Vesper resolved,
       the lock colour without, and refuses the crossing while shut. */
    assert(box_count(MINT, 288, 104, 304, 106) > 10);
    game.p.cleared = (uint8_t)(STORY_KEEPERS & ~BIT(VESPER));
    game.redraw = FULL;
    paint();
    assert(box_count(PEACH, 288, 104, 304, 106) > 10);
    assert(box_count(PEACH, 291, 115, 302, 125) > 15);
    for (int i = 0; i < 6 && game.p.room == CROWN; ++i)
        press(RIGHT);
    assert(game.p.room == CROWN);
    game.p.cleared = STORY_KEEPERS;
    game.redraw = FULL;
    paint();
    assert(box_count(MINT, 288, 104, 304, 106) > 10);
    for (int i = 0; i < 16 && game.p.room == CROWN; ++i)
        press(RIGHT);
    assert(game.p.room == SHOAL);
    paint();

    /* A checkpoint loaded at the shoal paints exactly this room:
       the validator's accepted state is the renderer's state. */
    game.p.cleared = ALL_KEEPERS;
    game.p.x = 100;
    game.p.y = 105;
    game.redraw = FULL;
    paint();

    /* The battle header names the optional keeper and shows her
       appended portrait inside the shared frame. */
    battle_start(MORROW);
    paint();
    assert(box_count(IVORY, 10, 8, 60, 17) > 25);
    assert(box_count(IVORY, 140, 35, 180, 74) > 50);
    assert(box_count(GOLD, 142, 46, 145, 49) > 0);
    compare();
    puts("ok: shoal theme, water, board, warden portrait, HUD dot, doors both ways, battle header");
}

/* Phase 13: the Glass Song's visuals - dormant, lit and sung
   stations derived from shoal_step and bit 7 alone, the clue sign and
   the requirement dialogs, the HP meter's new maximum and the journal
   line, all through the real renderer. */
static void resonance_view(void) {
    start();
    press(0);
    new_game();
    game.settings = INSTANT;
    game.p.cleared = BIT(VESPER);
    game.p.progress = MEMORY_FLAGS;
    game.p.charm = TIDEGLASS;
    game.p.room = SHOAL;
    game.p.x = 88; /* the driftwood sign's neighbour, tile (5,3) */
    game.p.y = 56;
    game.p.hp = 1;
    /* face_stamp() would turn north from here; pre-set it so the
       dialogue frames keep the hero the field already drew. */
    game.facing = NORTH;
    game.redraw = FULL;
    paint();

    /* The clue sign carries the whole order across its two pages. */
    press(OK);
    assert(game.scene == TALK);
    assert(strstr(game.talk.page, "Keel first. Then Lantern."));
    while (game.scene == TALK) {
        while (game.talk.shown < game.talk.length) press(0);
        press(OK);
    }
    assert(game.scene == FIELD);
    assert(strstr(game.talk.page, "and let every Echo answer."));

    /* Dormant stations: frames, fills, glint and sun, no light yet. */
    game.p.x = 56;
    game.p.y = 72;
    game.redraw = FULL;
    paint();
    assert(game.shoal_step == 0);
    assert(box_count(NIGHT, 80, 88, 96, 104) > 30);    /* Keel frame */
    assert(box_count(SEA, 82, 91, 94, 101) > 60);      /* Keel fill */
    assert(box_count(MINT, 80, 88, 96, 104) == 0);
    assert(box_count(NIGHT, 144, 120, 160, 136) > 30); /* Lantern frame */
    assert(box_count(SEA, 146, 123, 158, 133) > 60);   /* Lantern fill */
    assert(box_count(MINT, 144, 120, 160, 136) == 0);
    assert(box_count(LILAC, 240, 88, 256, 104) > 30);  /* Dawn frame */
    assert(box_count(FOAM, 242, 90, 254, 102) > 60);   /* Dawn fill */
    assert(box_count(GOLD, 244, 92, 252, 100) > 10);   /* Dawn sun */
    assert(box_count(SEA, 240, 88, 256, 104) == 0);
    assert(box_count(MINT, 240, 88, 256, 104) == 0);
    /* The stations never overlap each other. */
    assert(box_count(NIGHT, 144, 88, 160, 104) == 0);
    assert(box_count(SEA, 96, 88, 144, 120) == 0);
    assert(box_count(SEA, 240, 104, 256, 120) == 0);
    /* The HP meter starts at one of twenty-two: a two-pixel peach
       bar (area 12) inside the 60-pixel track. */
    assert(box_count(PEACH, 205, 9, 264, 15) <= 18);

    /* Without Tideglass the pool explains itself and stays dark. */
    game.p.charm = NONE;
    press(OK);
    assert(game.scene == TALK);
    assert(strstr(game.talk.page, "Wear Tideglass"));
    while (game.scene == TALK) {
        while (game.talk.shown < game.talk.length) press(0);
        press(OK);
    }
    assert(game.scene == FIELD && game.shoal_step == 0);

    /* Keel lights first: a sun star on the pool only. */
    game.p.charm = TIDEGLASS;
    press(OK);
    assert(game.shoal_step == 1);
    assert(strstr(game.talk.page, "Keel hums low"));
    while (game.scene == TALK) {
        while (game.talk.shown < game.talk.length) press(0);
        press(OK);
    }
    /* Probed on the field frame: the dialogue box covers the pools. */
    assert(box_count(SUN, 84, 93, 92, 101) > 0);
    assert(box_count(MINT, 80, 88, 96, 104) == 0);
    assert(box_count(MINT, 144, 120, 160, 136) == 0);

    /* Lantern answers second. */
    game.p.x = 120;
    game.p.y = 72;
    game.facing = SOUTH; /* face_stamp() turns south to the Lantern */
    game.redraw = FULL;
    paint();
    assert(game.shoal_step == 1); /* the counter survives the repaint */
    press(OK);
    assert(game.shoal_step == 2);
    assert(strstr(game.talk.page, "Lantern answers"));
    while (game.scene == TALK) {
        while (game.talk.shown < game.talk.length) press(0);
        press(OK);
    }
    assert(box_count(SUN, 148, 125, 156, 133) > 0);
    assert(box_count(MINT, 148, 125, 156, 133) == 0);

    /* Without all three Echoes the glass stays quiet and the
       sequence scatters - then the test restores the facts it set. */
    game.p.progress &= (uint8_t)~MEMORY_DAWN;
    press(OK);
    assert(game.scene == TALK);
    assert(strstr(game.talk.page, "Carry all three Echoes"));
    while (game.scene == TALK) {
        while (game.talk.shown < game.talk.length) press(0);
        press(OK);
    }
    assert(game.scene == FIELD && game.shoal_step == 0);
    game.p.progress |= MEMORY_DAWN;
    game.shoal_step = 2; /* back to the state the song had reached */

    /* The journal line reads Quiet while the song is partial. */
    press(CLEAR);
    assert(game.scene == PAUSED && !game.row);
    press(DOWN);
    press(OK);
    assert(game.scene == ATLAS);
    press(OK);
    assert(game.scene == JOURNAL);
    assert(box_count(LILAC, 196, 147, 230, 155) > 0);   /* Shoal label */
    assert(box_count(GOLD, 250, 147, 281, 155) > 0);    /* Quiet */
    assert(box_count(MINT, 250, 147, 281, 155) == 0);
    assert(box_count(IVORY, 196, 142, 281, 157) == 0);  /* band stays clear */
    press(CLEAR);
    assert(game.scene == ATLAS);
    press(CLEAR);
    assert(game.scene == PAUSED);
    press(BACK);
    assert(game.scene == FIELD && game.shoal_step == 2);

    /* Dawn completes the song: permanent gold everywhere, mint
       stars, the sung line, and two new hit points on the meter. */
    game.p.x = 216;
    game.p.y = 72;
    game.facing = NORTH; /* face_stamp() turns north to the Dawn shore */
    game.redraw = FULL;
    paint();
    press(OK);
    assert(game.p.progress & SHOAL_RESONANCE);
    assert(game.shoal_step == 0);
    assert(strstr(game.talk.page, "answer as one"));
    while (game.scene == TALK) {
        while (game.talk.shown < game.talk.length) press(0);
        press(OK);
    }
    assert(game.scene == FIELD);
    assert(box_count(GOLD, 80, 88, 96, 104) > 30);
    assert(box_count(GOLD, 144, 120, 160, 136) > 30);
    assert(box_count(GOLD, 240, 88, 256, 104) > 30);
    assert(box_count(MINT, 84, 93, 92, 101) > 0);
    assert(box_count(MINT, 148, 125, 156, 133) > 0);
    assert(box_count(MINT, 244, 96, 252, 103) > 0);
    assert(game.p.hp == 3 && max_hp(&game.p) == 24);
    /* Three of twenty-four fill seven pixels: area 42. */
    assert(box_count(PEACH, 205, 9, 264, 15) >= 30);

    /* And the journal line reads Sung, still with no IVORY in the
       band the keepers and Echoes never touch. */
    press(CLEAR);
    press(DOWN);
    press(OK);
    press(OK);
    assert(game.scene == JOURNAL);
    assert(box_count(LILAC, 196, 147, 230, 155) > 0);
    assert(box_count(MINT, 250, 147, 281, 155) > 0);    /* Sung */
    assert(box_count(GOLD, 250, 147, 281, 155) == 0);
    assert(box_count(IVORY, 196, 142, 281, 157) == 0);
    press(CLEAR);
    press(CLEAR);
    press(BACK);
    assert(game.scene == FIELD);

    compare();
    game_init();
    puts("ok: Glass Song stations dormant, lit and sung, clue and requirement dialogs, HP meter, journal line");
}


/* Phase 16, battle feedback: the command panel's guidance, the ACT
   hint, the counter reply, the dodge labels, the guard frame, the HP
   meter's incremental repair and the mercy-ready state - every frame
   byte-identical to a cold repaint. Trust and HP only ever change
   inside a RESPONSE or across a pause, exactly as the live game does
   it, so the stats bar stays in step with the cold renderer. */
static void short_dodge(void) {
    /* Resolve the reply into a shortened attack: the limit is set
       before the dodge's first paint, so both renderers see it. */
    Input in = { .play = {OK, OK} };
    assert(game_step(&in));
    assert(game.scene == DODGE);
    game.battle.soul.limit = 48;
    paint();
}

/* Phase 17: every room glint, on only with its trigger, and the
   delivery transition — each sequence cold-compared as a whole. */
static void world_react_view(void) {
    /* Wreck Beach: Pip glows only after the letter is delivered. A
       background pebble shares the star's box, so count the delta. */
    start();
    paint();
    near_tile(BEACH, PIP);
    paint();
    unsigned before = box_count(SUN, 164, 102, 173, 111);
    game.p.letter = DELIVERED;
    game.redraw = FULL;
    paint();
    unsigned lit = box_count(SUN, 164, 102, 173, 111);
    assert(lit >= 9 && lit - before >= 7);
    compare();

    /* Lamplow: Fen and both pier lamps light together. */
    start();
    near_tile(QUAY, FEN);
    paint();
    assert(lcd[74 * GFX_LCD_WIDTH + 120] != SUN);
    assert(lcd[34 * GFX_LCD_WIDTH + 136] != SUN);
    assert(lcd[34 * GFX_LCD_WIDTH + 184] != SUN);
    game.p.letter = DELIVERED;
    game.redraw = FULL;
    paint();
    assert(lcd[74 * GFX_LCD_WIDTH + 120] == SUN);
    assert(lcd[34 * GFX_LCD_WIDTH + 136] == SUN);
    assert(lcd[34 * GFX_LCD_WIDTH + 184] == SUN);
    compare();

    /* Bellwood: the great tree after all three notes. */
    start();
    near_tile(WOOD, BOARD);
    paint();
    assert(lcd[34 * GFX_LCD_WIDTH + 64] != SUN);
    game.p.tune = 3;
    game.redraw = FULL;
    paint();
    assert(lcd[34 * GFX_LCD_WIDTH + 64] == SUN);
    compare();

    /* Ink Grotto: the pool glints once the Lens is taken. */
    start();
    near_tile(GROTTO, CACHE);
    paint();
    assert(lcd[76 * GFX_LCD_WIDTH + 144] != SUN);
    game.p.progress |= BIT(GROTTO);
    game.redraw = FULL;
    paint();
    assert(lcd[76 * GFX_LCD_WIDTH + 144] == SUN);
    compare();

    /* Wind Stair: the white feather once Gale is resolved. */
    start();
    near_tile(STAIR, CACHE);
    paint();
    assert(lcd[50 * GFX_LCD_WIDTH + 136] != IVORY);
    game.p.cleared |= BIT(GALE);
    game.redraw = FULL;
    paint();
    assert(lcd[50 * GFX_LCD_WIDTH + 136] == IVORY);
    compare();

    /* Bell Crown: the bell star once Vesper is resolved. */
    start();
    near_tile(CROWN, KEEPER);
    paint();
    assert(lcd[42 * GFX_LCD_WIDTH + 152] != SUN);
    game.p.cleared |= BIT(VESPER);
    game.redraw = FULL;
    paint();
    assert(lcd[42 * GFX_LCD_WIDTH + 152] == SUN);
    compare();

    /* The delivery itself: light appears on closing the text, exactly
       like a chest or a chime, and never through the dialogue box. */
    start();
    game.settings = INSTANT;
    near_tile(QUAY, FEN);
    game.p.letter = CARRIED;
    paint();
    assert(lcd[74 * GFX_LCD_WIDTH + 120] != SUN);
    press(OK); /* open and read */
    assert(game.scene == TALK);
    press(OK); /* Dear Dad */
    press(OK); /* the Shell reward */
    assert(game.scene == FIELD && game.p.letter == DELIVERED);
    assert(lcd[74 * GFX_LCD_WIDTH + 120] == SUN);
    assert(lcd[34 * GFX_LCD_WIDTH + 136] == SUN);
    compare();

    /* Room transitions never carry a glint across or lose one back. */
    start();
    near_tile(QUAY, BOARD); /* lands at (96,104), above the sign */
    game.p.letter = DELIVERED;
    paint();
    assert(lcd[74 * GFX_LCD_WIDTH + 120] == SUN);
    /* Walk to the south door: right along the clear lane, down to the
       threshold, one step across, and straight back up. */
    for (int i = 0; i < 12; ++i) press(RIGHT);
    for (int i = 0; i < 24; ++i) press(DOWN);
    assert(game.p.room == QUAY && game.p.x == 120 && game.p.y == 152);
    press(DOWN);
    assert(game.p.room == WOOD);
    assert(lcd[74 * GFX_LCD_WIDTH + 120] != SUN);
    assert(lcd[34 * GFX_LCD_WIDTH + 136] != SUN);
    assert(lcd[106 * GFX_LCD_WIDTH + 168] != SUN);
    press(UP); /* straight back to town */
    assert(game.p.room == QUAY && game.p.y == 152);
    assert(lcd[74 * GFX_LCD_WIDTH + 120] == SUN);
    assert(lcd[34 * GFX_LCD_WIDTH + 136] == SUN);
    compare();

    puts("ok: six room glints on trigger, off without it, delivery and transitions");
}

/* Phase 17: every new authored line fits the three-line box and the
   x59..308 text column; driven pages render clear of the border and
   the letter choice keeps its two halves apart. */
static void story_panels_view(void) {
    static const char *const lines[] = {
        /* context boards */
        "East gate stands open.",
        "North gate is open.",
        "One note still rings.",
        "All three notes sung.",
        "Chest stands open.",
        "Gale's watch ends.",
        /* defeated stones */
        "Clack still counts.",
        "Bell is silent.",
        "Ink is dry.",
        "Watch is over.",
        "Stars are out.",
        "Glass bird sleeps.",
        /* spared follow-ups */
        "Four locks counted.",
        "Three voices hum.",
        "You carried dawn.",
        "Mail boat went.",
        "Keel's light rides.",
        "Pools sing back.",
        /* letter follow-up */
        "The harbour lamp burns.",
        /* the new objective */
        "Deliver the letter"
    };
    for (unsigned i = 0; i < sizeof lines / sizeof lines[0]; ++i) {
        size_t n = strlen(lines[i]);
        assert(n <= 30);
        /* x59 + width must stay inside the box's inner edge at 308. */
        assert(gfx_GetStringWidth(lines[i]) <= 249);
    }

    /* A contextual page renders all three lines clear of the border. */
    start();
    game.settings = INSTANT;
    near_tile(QUAY, FEN);
    game.p.letter = CARRIED;
    paint();
    press(OK);
    assert(game.scene == TALK); /* page one of two */
    press(OK); /* the Shell reward: three full lines */
    assert(game.scene == TALK);
    assert(box_count(IVORY, 59, 181, 306, 189) > 10);   /* third line */
    assert(box_count(IVORY, 308, 133, 320, 217) == 0);  /* never the rim */
    press(OK);
    assert(game.scene == FIELD);
    compare();

    /* Pip's choice keeps both halves legible and separated. */
    start();
    game.settings = INSTANT;
    near_tile(BEACH, PIP);
    paint();
    press(OK);
    assert(game.scene == TALK && game.talk.choice == LETTER &&
           game.talk.shown == game.talk.length);
    assert(box_count(SUN, 36, 191, 154, 209) > 100);   /* selected row */
    assert(box_count(IVORY, 186, 197, 284, 205) > 10); /* the other row */
    press(BACK); /* cancel without moving */
    assert(game.scene == FIELD);
    compare();

    puts("ok: new story pages fit three lines, clear the border, choices stay apart");
}

static void combat_feedback(void) {
    start();
    new_game();
    game.settings = INSTANT;
    battle_start(CLACK);
    paint();
    assert(box_count(IVORY, 70, 110, 250, 120) > 60);   /* intro line */
    assert(box_count(LILAC, 100, 129, 220, 138) > 40);  /* ACT guidance */
    assert(box_count(SUN, 17, 151, 86, 171) > 600);     /* selected FIGHT */
    assert(box_count(DENIM, 89, 151, 158, 171) > 50);   /* unselected frame */

    /* ACT screen: heading plus the keeper-specific hint. */
    press(DOWN);
    press(OK);
    assert(game.scene == ACT);
    paint();
    assert(box_count(SUN, 140, 107, 180, 117) > 15);    /* ACT heading */
    assert(box_count(IVORY, 90, 127, 230, 137) > 50);   /* hint */

    /* A wrong answer answers in the keeper's own words, then counters.
       Fill trust inside the RESPONSE frame so the stats bar repaints
       with both trust boxes lit, exactly like a real final ACT. */
    press(DOWN);
    press(OK);
    assert(game.scene == RESPONSE && !game.battle.damage);
    paint();
    assert(box_count(IVORY, 25, 114, 230, 124) > 60);   /* rebuke text */
    assert(box_count(SUN, 120, 165, 200, 174) > 20);    /* "2nd > dodge!" */
    assert(box_count(FOAM, 8, 224, 312, 232) > 40);     /* footer */
    game.battle.trust = enemies[CLACK].steps;
    paint();
    assert(box_count(MINT, 266, 7, 296, 17) > 20);      /* trust boxes lit */

    short_dodge();
    /* Guard lights the frame; the HP meter repairs in place. */
    game.battle.soul.guard = 200;
    paint();
    assert(box_count(PEACH, 75, 95, 245, 97) > 150);
    assert(box_count(MINT, 75, 95, 245, 97) == 0);
    assert(box_count(MINT, 117, 200, 177, 206) > 250);  /* full bar */
    game.p.hp = 12;
    paint();
    assert(box_count(MINT, 117, 200, 153, 206) > 150);  /* 12/20 fill */
    assert(box_count(MINT, 153, 200, 177, 206) == 0);   /* cleared tail */
    /* Pause and resume refreshes the stats bar with the new HP. */
    press(CLEAR);
    assert(game.scene == PAUSED);
    press(BACK);
    assert(game.scene == DODGE);

    /* Ride the shortened attack out to the command panel. */
    while (game.scene == DODGE)
        press(game.battle.soul.tick & 32 ? RIGHT | UP : LEFT | DOWN);
    assert(game.scene == COMMAND);

    /* Full trust turns the panels ready: ACT confirms, MERCY is mint. */
    while (game.row != 1) press(DOWN);
    press(OK);
    assert(game.scene == ACT);
    paint();
    assert(box_count(IVORY, 70, 127, 250, 137) > 40);   /* "They trust you." */
    press(OK);
    assert(game.scene == RESPONSE);
    paint();
    press(OK);
    assert(game.scene == COMMAND);
    while (game.row != 3) press(DOWN);
    press(OK);
    assert(game.scene == MERCY);
    paint();
    assert(box_count(IVORY, 70, 127, 250, 137) > 40);   /* "They trust you." */
    assert(box_count(SUN, 138, 107, 182, 117) > 15);    /* MERCY heading */
    assert(box_count(SUN, 21, 151, 155, 169) > 800);    /* selected Spare */
    press(BACK);
    assert(game.scene == COMMAND);
    compare();
    puts("ok: command guidance, ACT hint, counter reply, dodge labels, guard, HP and mercy ready");
}

/* Phase 16, strike stripe: the mint zone is exactly the perfect
   window (marker centres 152..168), the bands mirror about the
   stripe's centre, and the marker lands where the player aims. */
static void strike_alignment(void) {
    start();
    new_game();
    game.settings = INSTANT;
    battle_start(CLACK);
    paint();
    press(OK);
    assert(game.scene == STRIKE);
    /* Park the marker clear of the sampled span. */
    game.battle.cursor = 124;
    press(0);
    assert(game.battle.cursor == 128);
    assert(lcd[140 * GFX_LCD_WIDTH + 100] == WINE);
    assert(lcd[140 * GFX_LCD_WIDTH + 125] == RED);
    assert(lcd[140 * GFX_LCD_WIDTH + 145] == ORANGE);
    assert(lcd[140 * GFX_LCD_WIDTH + 151] == ORANGE);   /* was MINT pre-16 */
    assert(lcd[140 * GFX_LCD_WIDTH + 169] == ORANGE);   /* was MINT pre-16 */
    assert(lcd[140 * GFX_LCD_WIDTH + 176] == ORANGE);
    assert(lcd[140 * GFX_LCD_WIDTH + 196] == RED);
    assert(lcd[140 * GFX_LCD_WIDTH + 221] == WINE);
    /* Perfect window: every centre the mint stripe claims. */
    for (int x = 152; x <= 168; ++x) {
        uint8_t c = lcd[140 * GFX_LCD_WIDTH + x];
        assert(c == MINT || c == SEA);
    }
    /* Symmetric gradients about the stripe's centre. */
    static const int pairs[][2] = {
        {100, 221}, {125, 196}, {145, 176}, {151, 170}, {155, 166}, {160, 161}
    };
    for (unsigned i = 0; i < sizeof pairs / sizeof pairs[0]; ++i)
        assert(lcd[140 * GFX_LCD_WIDTH + pairs[i][0]] ==
               lcd[140 * GFX_LCD_WIDTH + pairs[i][1]]);
    /* The marker itself lands on its frame. */
    game.battle.cursor = 84;
    press(0);
    assert(game.battle.cursor == 88);
    assert(lcd[140 * GFX_LCD_WIDTH + 168] == IVORY);
    assert(lcd[140 * GFX_LCD_WIDTH + 155] == MINT);
    game.battle.cursor = 68;
    press(0);
    assert(game.battle.cursor == 72);
    assert(lcd[140 * GFX_LCD_WIDTH + 152] == IVORY);
    assert(lcd[140 * GFX_LCD_WIDTH + 165] == MINT);
    compare();
    puts("ok: strike stripe exactly matches the perfect window with symmetric bands");
}

/* Phase 18: the title's passive checkpoint status. The hint line at
   y76 switches between the version (LILAC) and a passive message
   (PEACH) for damaged / recovered / unreadable storage, and the
   Continue row only lights (IVORY) when a verified Player exists —
   otherwise it reads dim (HAZE). */
static void save_status_view(void) {
    start();
    press(0); /* boot -> title */

    /* Empty machine: version line, Continue dim. */
    game.save_state = MISSING;
    game.redraw = FULL;
    paint();
    assert(box_count(LILAC, 177, 76, 300, 84) > 10);   /* version line */
    assert(box_count(PEACH, 177, 76, 300, 84) == 0);   /* no message */
    assert(box_count(HAZE, 197, 113, 270, 125) > 10);  /* Continue dim */

    /* A verified save lights Continue and keeps the version line. */
    game.save_state = READY;
    game.redraw = FULL;
    paint();
    assert(box_count(IVORY, 197, 113, 270, 125) > 10); /* Continue lit */
    assert(box_count(HAZE, 197, 113, 270, 125) == 0);
    assert(box_count(LILAC, 177, 76, 300, 84) > 10);

    /* Recovered storage: passive message, Continue still lit. */
    game.save_state = RECOVERED;
    game.redraw = FULL;
    paint();
    assert(box_count(PEACH, 177, 76, 300, 84) > 10);   /* Backup found */
    assert(box_count(IVORY, 197, 113, 270, 125) > 10);
    assert(box_count(LILAC, 177, 76, 300, 84) == 0);

    /* An I/O failure: "Save unreadable", never the version line and
       never a lit Continue. */
    game.save_state = IO_ERROR;
    game.redraw = FULL;
    paint();
    assert(box_count(PEACH, 177, 76, 300, 84) > 10);   /* Save unreadable */
    assert(box_count(LILAC, 177, 76, 300, 84) == 0);
    assert(box_count(HAZE, 197, 113, 270, 125) > 10);  /* Continue dim */

    /* Damaged storage: message plus dim, same shape as IO_ERROR. */
    game.save_state = DAMAGED;
    game.redraw = FULL;
    paint();
    assert(box_count(PEACH, 177, 76, 300, 84) > 10);   /* Save damaged */
    assert(box_count(HAZE, 197, 113, 270, 125) > 10);

    compare();
    puts("ok: passive save status line, dim Continue, version only when no message");
}

int main(void) {
    assets();
    counter();
    menus();
    gallery_view();
    save_status_view();
    atlas_view();
    journal_view();
    shoal_map_journal();
    shoal_view();
    resonance_view();
    echoes_view();
    tide_options_view();
    charm_view();
    daybreak_view();
    tidelight_gallery();
    tidelight_view();
    walking();
    faces();
    dialogue();
    combat_feedback();
    strike_alignment();
    world_react_view();
    story_panels_view();
    combat();
    return 0;
}
