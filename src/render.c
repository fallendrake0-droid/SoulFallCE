#include "ui.h"
#include "render.h"

_Static_assert(GFX_LCD_WIDTH == 320 && GFX_LCD_HEIGHT == 240, "Unexpected LCD size");

/* Only swaps change page parity. The old cursor on the draw page
   need not be the cursor we just navigated away from on the LCD. */
typedef struct { int x; uint8_t y, shown; } Pen;
static union { Pen pen; Menu menu; } history[2];
static uint8_t page, previous_scene;
/* After a swap, pending says what the new draw page would need to
   inherit from the LCD. CLEAN means no copy, not identical pages: each
   page can retain its own pen, cursor or actor positions. A cold paint
   discards any debt. KEEP_ROOM and INTERRUPTED can instead swap back.
   A box's original row doubles as its repair code: the first walk after
   dismissal can already cross y=80. */
enum { CLEAN, SCREEN, WALK, PROMPT, PANEL, LOWER, HIT, STATS, KEEP_ROOM, INTERRUPTED,
       BOX_H = 84, ABOVE = 23, BELOW = 217 - BOX_H };
static uint8_t pending;

void render_init(void) {
    gfx_Begin();
    gfx_SetDrawBuffer();
    art_init();
    gfx_SetTextScale(1, 1); /* Use the unscaled GraphX path even on the first title. */
    page = 0;
    pending = CLEAN;
    previous_scene = BOOT;
}

void render_shutdown(void) {
    gfx_End();
}

bool dirty_row(uint8_t i) {
    /* Both dialogue choices first appear on the last reveal tick. */
    if (game.redraw == FULL || game.scene == TALK) return true;
    const Menu *old = &history[page].menu;
    if (old->row != game.row) return i == old->row || i == game.row;
    /* A toggle or item use can change a label without moving the cursor. */
    return i == game.row && (game.scene == OPTIONS || (game.scene == PAUSED && i == 3) ||
                             (game.scene == PACK && old->hp != game.p.hp));
}

void type_text(int x, uint8_t y) {
    Pen *p = &history[page].pen;
    if (game.redraw == FULL) {
        p->x = x;
        p->y = y;
        p->shown = 0;
    }
    if (p->shown < game.talk.shown) {
        gfx_SetTextFGColor(IVORY);
        gfx_SetTextXY(p->x, p->y);
        const char *next = game.talk.page + p->shown;
        uint8_t count = game.talk.shown - p->shown;
        p->shown = game.talk.shown;
        do {
            char c = *next++;
            /* GraphX text is unclipped by default. Malformed authored text
               must not run past the third line or into the next LCD page. */
            if (c == '\n') {
                if (p->y == y + 28) {
                    p->shown = game.talk.length;
                    break;
                }
                p->y += 14;
                gfx_SetTextXY(x, p->y);
            } else if ((unsigned)gfx_GetTextX() <= GFX_LCD_WIDTH - 8u) gfx_PrintChar(c);
        } while (--count);
        p->x = gfx_GetTextX();
    }
}

/* These two placements keep the three text lines and the choices clear
   of the player, the top HUD (0..22) and the footer (217..239). */
static void draw_dialogue(uint8_t y) {
    if (game.redraw == FULL) {
        border(6, y, 308, BOX_H, 6, GOLD);
        rect(12, y + 5, 296, BOX_H - 10, NIGHT);
        rect(16, y + 16, 36, 36, BLUE);
        sprite(game.talk.face, 18, y + 18, 2);
        text(59, y + 8, SUN, game.talk.speaker);
        footer(game.talk.choice ? "2nd: choose   DEL: cancel   CLEAR: pause" :
                                  "2nd / ENTER: next    CLEAR: pause");
    }
    type_text(59, y + 20);
    if (game.talk.shown != game.talk.length) return;
    if (game.talk.choice) {
        bool letter = game.talk.choice == LETTER;
        option(35, y + 58, 120, letter ? "Take it" : "Ring bell", 0);
        option(164, y + 58, 120, letter ? "Not now" : "Stay", 1);
    } else {
        text(258, y + 64, MINT, "2nd >");
    }
}

/* Both LCD pages retain the last complete counter while paused. No extra
   copy of the counter, panel or screen is needed in ordinary RAM. */
static void draw_test(const Input *input, const Timing *timer, bool full) {
    static const uint8_t masks[] = {LEFT, UP, DOWN, RIGHT, SECOND, ENTER};
    static const char *const names[] = {"LEFT", "UP", "DOWN", "RIGHT", "2nd", "ENTER"};
    _Static_assert(sizeof masks == sizeof names / sizeof names[0], "Missing key label");
    bool paused = game.scene == PAUSED;
    if (full) {
        night_sky();
        center(160, 14, FOAM, "SOULFALLCE");
        heading(32, "ENGINE TEST");
        rect(22, 61, 276, 86, INK);
        frame(24, 63, 272, 82, GOLD);
        rect(44, 94, 232, 1, DENIM);
        text(176, 104, IVORY, "Target: ");
        gfx_PrintUInt(timer->fps, 1);
        gfx_PrintString(" Hz");
        text(48, 124, LILAC, "Frame:");
#ifdef DEBUG
        text(176, 124, LILAC, "Ticks:");
#endif
        center(160, 160, IVORY, "Hold keys to light them up");
        footer("MODE: pause/resume   DEL: title   CLEAR: exit");
    }
    if (full || game.scene != previous_scene) {
        if (!full) {
            rect(44, 77, 232, 8, INK);
            rect(48, 104, 120, 8, INK);
        }
        center(160, 77, paused ? SUN : MINT, paused ? "Engine status: Paused" : "Engine status: Running");
        text(48, 104, IVORY, paused ? "State: PAUSED" : "State: TEST");
        if (!full) {
            gfx_BlitRectangle(gfx_buffer, 44, 77, 232, 8);
            gfx_BlitRectangle(gfx_buffer, 48, 104, 120, 8);
        }
    }
    if (!paused) {
        /* Four digits suffice early in a run. Always clear eight on a
           24-bit wrap or resume: the previous number may have been wider. */
        uint8_t width = timer->frames && timer->frames < 10000 && previous_scene == TEST ? 32 : 64;
        if (!full) rect(97, 124, width, 8, INK);
        gfx_SetTextFGColor(SUN);
        gfx_SetTextXY(97, 124);
        gfx_PrintUInt(timer->frames, 1);
#ifdef DEBUG
        if (!full) rect(225, 124, 48, 8, INK);
        gfx_SetTextXY(225, 124);
        if (timer->delta <= UINT16_MAX) gfx_PrintUInt((unsigned)timer->delta, 1);
        else gfx_PrintString(">65535");
        if (!full) gfx_BlitRectangle(gfx_buffer, 225, 124, 48, 8);
#endif
        if (!full) gfx_BlitRectangle(gfx_buffer, 97, 124, width, 8);
    }
    uint8_t changed = input->play.changed;
    if (!full && !changed) return;
    for (uint8_t i = 0; i < sizeof masks; ++i) {
        if (!full && !(changed & masks[i])) continue;
        int x = 24 + 46 * i;
        bool on = input->play.held & masks[i];
        rect(x, 179, 42, 22, on ? MINT : BLUE);
        center(x + 21, 186, on ? INK : FOAM, names[i]);
        if (!full) gfx_BlitRectangle(gfx_buffer, (unsigned)x, 179, 42, 22);
    }
}

/* All copies go through GraphX, including its post-swap LCD wait. A
   replacement panel or dialogue page covers the previous one entirely. */
static void sync_page(bool full, uint8_t box) {
    if (pending == WALK || pending == PROMPT) {
        sync_walk(pending == PROMPT);
        return;
    }
    /* On the first incremental draw the page will inherit the visible
       page's cursor or pen. Later draws use this page's own history. */
    if (!full) history[page] = history[page ^ 1];
    switch (pending) {
    case INTERRUPTED: case SCREEN:
        if (box) {
            /* Only the room visible outside the new box and footer. */
            gfx_BlitLines(gfx_screen, 0, box);
            if (box == ABOVE) gfx_BlitLines(gfx_screen, ABOVE + BOX_H, BELOW - ABOVE);
            gfx_BlitRectangle(gfx_screen, 0, box, 6, BOX_H);
            gfx_BlitRectangle(gfx_screen, 314, box, 6, BOX_H);
        } else gfx_BlitScreen();
        break;
    case PANEL: if (!full) gfx_BlitLines(gfx_screen, 96, 86); break;
    case HIT: gfx_BlitLines(gfx_screen, 48, 192); break;
    case LOWER: gfx_BlitLines(gfx_screen, 92, 148); break;
    case STATS: gfx_BlitLines(gfx_screen, 0, 23); break;
    case ABOVE: case BELOW:
        if (full) break;
        if (game.scene == TALK && game.talk.face == WELL)
            gfx_BlitRectangle(gfx_screen, 184, 8, 136, 8);
        gfx_BlitLines(gfx_screen, pending, BOX_H);
        gfx_BlitLines(gfx_screen, 225, 8);
        break;
    }
}

static void present(void) {
    gfx_SwapDraw();
    page ^= 1;
    previous_scene = game.scene;
}

void render(const Input *input, const Timing *timer) {
    bool full = game.redraw == FULL;
    if (game.scene == TEST || (game.scene == PAUSED && game.resume == TEST)) {
        /* The live panel patches both pages in place. Only its first
           update can still owe a copy of the static background. */
        if (!full && pending) gfx_BlitScreen();
        draw_test(input, timer, full);
        if (!full) {
            pending = CLEAN;
            previous_scene = game.scene;
            return;
        }
        pending = SCREEN;
        present();
        return;
    }
    /* Only consecutive, live battle panels share a portrait. A pause,
       retry, defeat or new encounter must start with a fresh backdrop. */
    uint8_t prior = full && previous_scene >= COMMAND && previous_scene <= DODGE &&
                    game.scene >= COMMAND && game.scene <= DODGE ? previous_scene : BOOT;
    bool box = full && game.scene == TALK && (previous_scene == FIELD || previous_scene == TALK);
    uint8_t box_y = game.p.y < 80 ? BELOW : ABOVE;
    bool reveal = pending == KEEP_ROOM && game.scene == FIELD;
    /* A choice can be cancelled without moving. Until its first cursor
       change the hidden field is intact. At that change copy the box
       instead, before applying the selection to the hidden page. */
    if (pending == KEEP_ROOM && !full) pending = box_y;
    Menu *old = &history[page].menu;
    /* Until the first cursor change, the hidden page (including its
       pen) still shows the paused text or the title we just left. */
    if (pending == INTERRUPTED && (game.scene == TALK || game.scene == RESPONSE || game.scene == TITLE)) {
        pending = SCREEN;
        present();
        return;
    }
    if (pending && (!full || prior || box)) sync_page(full, box ? box_y : 0);
    pending = full ? SCREEN : CLEAN;
    switch (game.scene) {
    case TITLE: draw_title(old); break;
    case PAUSED:
        if (previous_scene == RESPONSE || (previous_scene == TALK && stable_field()))
            pending = INTERRUPTED;
        draw_pause(old);
        break;
    case OPTIONS: case CREDITS:
        if (previous_scene == TITLE) pending = INTERRUPTED;
        if (game.scene == OPTIONS) draw_settings();
        else draw_credits();
        break;
    case GALLERY:
        /* Opened from the title: keep the hidden title page until the
           first cursor change, exactly like Options and Credits. */
        if (previous_scene == TITLE) pending = INTERRUPTED;
        draw_gallery();
        break;
    case FIELD:
        if (reveal) pending = box_y;
        else {
            bool changed = draw_field(full);
            if (!full) pending = changed ? PROMPT : WALK;
        }
        break;
    case TALK:
        if (full && !box) draw_field(true);
        else if (box && game.talk.face == WELL) {
            /* Healing is visible immediately, not only on closing the text. */
            rect(184, 8, 136, 8, INK);
            hp_meter(184, 8);
        }
        if (box) {
            bool complete = game.talk.shown == game.talk.length;
            pending = previous_scene == FIELD && complete && stable_field() ? KEEP_ROOM : box_y;
        }
        draw_dialogue(box_y);
        break;
    case LEAVE: case PACK: draw_pause(old); break;
    case ATLAS: draw_atlas(old); break;
    case JOURNAL: draw_journal(); break;
    case ENDING: draw_ending(); break;
    case COMMAND: case ACT: case ITEM: case MERCY:
    case STRIKE: case RESPONSE: case DODGE: case FALLEN:
        draw_battle(prior, page);
        if (prior) {
            if (game.scene == RESPONSE) {
                /* An instant reply cannot animate. Only its stats persist. */
                if (game.talk.shown == game.talk.length) pending = STATS;
            } else if (prior <= MERCY && game.scene <= MERCY) pending = PANEL;
            else pending = game.scene == DODGE && game.battle.damage ? HIT : LOWER;
        }
        break;
    default: return; /* BOOT, EXIT and invalid scenes have no pixels. */
    }
    if (game.scene != TALK && game.scene != RESPONSE) {
        old->row = game.row;
        old->hp = game.p.hp;
    }
    present();
}
