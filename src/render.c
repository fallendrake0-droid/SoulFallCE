#include "ui.h"
#include "render.h"

void render_init(void) {
    art_init();
}

/* Each LCD page has its own pen. Append only what that page has not seen.
   A full drawing resets both pens, including on resume from pause. */
typedef struct { int x; uint8_t y, shown; } Pen;
static Pen pens[2];
static uint8_t page, previous_scene;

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

void render(void) {
    bool full = game.redraw == FULL;
    bool panel = full && previous_scene >= COMMAND && previous_scene <= MERCY &&
                 game.scene >= COMMAND && game.scene <= STRIKE;
    /* The spring changes HP immediately: refresh its background HUD too. */
    bool box = full && game.scene == TALK && game.talk.face != WELL &&
               (previous_scene == FIELD || previous_scene == TALK);
    uint8_t box_y = game.p.y < 80 ? 217 - BOX_H : 23;
    switch (game.scene) {
    case TITLE: draw_title(); break;
    case OPTIONS: draw_settings(); break;
    case CREDITS: draw_credits(); break;
    case FIELD: draw_field(full); break;
    case TALK:
        if (full && !box) draw_field(true);
        draw_dialogue(box_y);
        break;
    case PAUSED: case LEAVE: case PACK: draw_pause(); break;
    case ENDING: draw_ending(); break;
    default: draw_battle(panel); break;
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
