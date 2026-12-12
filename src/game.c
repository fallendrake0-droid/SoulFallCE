#include <stddef.h>
#include "game.h"
#include "save.h"

Game game;

void screen(uint8_t scene) {
    game.scene = scene;
    game.row = 0;
    game.redraw = FULL;
    game.notice = NULL;
}

void title_screen(void) {
    screen(TITLE);
    game.save_state = save_load(NULL);
    game.row = game.save_state >= READY;
}

void game_init(uint8_t keys) {
    game.last_keys = keys;
    title_screen();
}

bool select_row(uint8_t press, uint8_t count) {
    if (press & (UP | LEFT)) {
        if (!game.row) game.row = count;
        --game.row;
    } else if (press & (DOWN | RIGHT)) {
        if (++game.row == count) game.row = 0;
    } else return false;
    game.notice = NULL;
    game.redraw = MOTION;
    return true;
}

static void title_step(uint8_t press) {
    if (press & (CLEAR | BACK)) screen(QUIT);
    else if (!(press & OK)) select_row(press, 4);
    else switch (game.row) {
    case 0: new_game(); introduction(); break;
    case 1:
        game.save_state = save_load(&game.p);
        if (game.save_state >= READY) screen(FIELD);
        else {
            game.notice = game.save_state == DAMAGED ? "Save damaged" : "No save yet";
            game.redraw = MOTION;
        }
        break;
    case 2: screen(OPTIONS); break;
    case 3: screen(CREDITS); break;
    }
}

static void pause_step(uint8_t press) {
    bool field = game.resume == FIELD;
    if ((press & (BACK | CLEAR)) || (!game.row && (press & OK))) {
        screen(game.resume);
        game.row = game.resume_row;
    } else if (!(press & OK)) select_row(press, field ? 5 : 2);
    else if (!field || game.row == 4) screen(LEAVE);
    else if (game.row == 1) screen(PACK);
    else if (game.row == 2) {
        switch_charm();
        game.redraw = MOTION;
    } else {
        game.notice = save_write(&game.p) ? "Saved" : "Save failed - check RAM";
        game.redraw = MOTION;
    }
}

void game_step(uint8_t keys) {
    uint8_t press = keys & ~game.last_keys;
    game.last_keys = keys;
    game.redraw = STILL;
    uint8_t scene = game.scene;
    bool can_pause = scene == FIELD || scene == TALK || (scene >= COMMAND && scene <= DODGE);
    if (((press & CLEAR) && can_pause) || ((press & BACK) && scene == COMMAND)) {
        game.resume = scene;
        game.resume_row = game.row;
        screen(PAUSED);
        return;
    }
    switch (scene) {
    case TITLE: title_step(press); break;
    case OPTIONS:
        if ((press & (BACK | CLEAR)) || (game.row == 2 && (press & OK))) {
            screen(TITLE);
            game.row = 2;
        } else if (game.row != 2 && (press & (OK | LEFT | RIGHT))) {
            game.settings ^= game.row ? GENTLE : INSTANT;
            game.redraw = MOTION;
        } else select_row(press & (UP | DOWN), 3);
        break;
    case CREDITS:
        if (press & (OK | BACK | CLEAR)) {
            screen(TITLE);
            game.row = 3;
        }
        break;
    case FIELD: world_step(keys, press); break;
    case TALK: talk_step(press); break;
    case PAUSED: pause_step(press); break;
    case PACK:
        if (press & (BACK | CLEAR)) {
            screen(PAUSED);
            game.row = 1;
        } else if (press & OK) {
            game.notice = use_item(game.row) ? "Restored HP" :
                          game.p.stock[game.row] ? "HP already full" : "None left";
            game.redraw = MOTION;
        } else select_row(press, ITEMS);
        break;
    case LEAVE:
        if ((press & OK) && game.row) title_screen();
        else if (press & (OK | BACK | CLEAR)) screen(PAUSED);
        else select_row(press, 2);
        break;
    case ENDING:
        if (press & (OK | BACK | CLEAR)) title_screen();
        break;
    default: battle_step(keys, press); break;
    }
}
