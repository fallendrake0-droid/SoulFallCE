#include "ui.h"
#include "render.h"

_Static_assert(GFX_LCD_WIDTH == 320 && GFX_LCD_HEIGHT == 240, "Unexpected LCD size");

/* Each LCD page has its own pen. Append only what that page has not seen.
   A full drawing resets both pens, including on resume from pause. */
typedef struct { int x; uint8_t y, shown; } Pen;
static Pen pens[2];
static uint8_t page, previous_scene;

void render_init(void) {
    gfx_Begin();
    gfx_SetDrawBuffer();
    art_init();
    page = 0;
    previous_scene = BOOT;
}

void render_shutdown(void) {
    gfx_End();
}

void type_text(int x, uint8_t y) {
    Pen *p = &pens[page];
    if (game.redraw == FULL) {
        p->x = x;
        p->y = y;
        p->shown = 0;
    }
    if (p->shown < game.talk.shown) {
        gfx_SetTextFGColor(IVORY);
        gfx_SetTextXY(p->x, p->y);
        do {
            char c = game.talk.page[p->shown++];
            /* GraphX text is unclipped by default. Malformed authored text
               must not run past the third line or into the next LCD page. */
            if (c == '\n') {
                if (p->y == y + 28) {
                    p->shown = game.talk.length;
                    break;
                }
                p->y += 14;
                gfx_SetTextXY(x, p->y);
            } else if (gfx_GetTextX() <= GFX_LCD_WIDTH - 8) gfx_PrintChar(c);
        } while (p->shown < game.talk.shown);
        p->x = gfx_GetTextX();
    }
    if (game.redraw == FULL) pens[page ^ 1] = *p;
}

/* These two placements keep the three text lines and the choices clear
   of the player, the top HUD (0..22) and the footer (217..239). */
enum { BOX_H = 84 };
static void draw_dialogue(uint8_t y) {
    if (game.redraw == FULL) {
        rect(6, y, 308, BOX_H, INK);
        frame(8, y + 2, 304, BOX_H - 4, GOLD);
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
        rect(35, y + 58, 250, 20, NIGHT);
        option(35, y + 58, 120, letter ? "Take it" : "Ring bell", !game.row);
        option(164, y + 58, 120, letter ? "Not now" : "Stay", game.row);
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
        rect(97, 124, 64, 8, INK);
        gfx_SetTextFGColor(SUN);
        gfx_SetTextXY(97, 124);
        gfx_PrintUInt(timer->frames, 1);
#ifdef DEBUG
        rect(225, 124, 48, 8, INK);
        gfx_SetTextXY(225, 124);
        if (timer->delta <= UINT16_MAX) gfx_PrintUInt((unsigned)timer->delta, 1);
        else gfx_PrintString(">65535");
        if (!full) gfx_BlitRectangle(gfx_buffer, 225, 124, 48, 8);
#endif
        if (!full) gfx_BlitRectangle(gfx_buffer, 97, 124, 64, 8);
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

void render(const Input *input, const Timing *timer) {
    bool full = game.redraw == FULL;
    bool panel = full && previous_scene >= COMMAND && previous_scene <= MERCY &&
                 game.scene >= COMMAND && game.scene <= STRIKE;
    /* The spring changes HP immediately: refresh its background HUD too. */
    bool box = full && game.scene == TALK && game.talk.face != WELL &&
               (previous_scene == FIELD || previous_scene == TALK);
    uint8_t box_y = game.p.y < 80 ? 217 - BOX_H : 23;
    switch (game.scene) {
    case TITLE: draw_title(); break;
    case PAUSED:
        if (game.resume != TEST) {
            draw_pause();
            break;
        }
        /* fall through */
    case TEST:
        draw_test(input, timer, full);
        if (!full) {
            previous_scene = game.scene;
            return;
        }
        break;
    case OPTIONS: draw_settings(); break;
    case CREDITS: draw_credits(); break;
    case FIELD: draw_field(full); break;
    case TALK:
        if (full && !box) draw_field(true);
        draw_dialogue(box_y);
        break;
    case LEAVE: case PACK: draw_pause(); break;
    case ENDING: draw_ending(); break;
    case COMMAND: case ACT: case ITEM: case MERCY:
    case STRIKE: case RESPONSE: case DODGE: case FALLEN:
        draw_battle(panel);
        break;
    default: return; /* BOOT, EXIT and invalid scenes have no pixels. */
    }
    gfx_SwapDraw();
    page ^= 1;
    previous_scene = game.scene;
    /* When the background was already identical, propagate only changed
       bands. Static one-shot scenes never need a copy at all. */
    if (panel) gfx_BlitLines(gfx_screen, 96, game.scene == STRIKE ? 144 : 86);
    else if (box) {
        gfx_BlitLines(gfx_screen, box_y, BOX_H);
        gfx_BlitLines(gfx_screen, 217, 23);
    } else if (full) {
        if (game.scene != CREDITS && game.scene != ENDING) gfx_BlitScreen();
    } else if (game.scene == FIELD) sync_walk();
}
