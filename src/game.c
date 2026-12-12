#include <string.h>
#include "game.h"
#include "save.h"

Game game;

void screen(uint8_t scene) {
    /* Leave the old menu without leaking its cursor or transient text.
       BOOT is entered only by game_init. Invalid destinations fail closed. */
    if (scene == BOOT || scene > EXIT) scene = EXIT;
    game.scene = scene;
    game.row = 0;
    game.redraw = scene == EXIT ? STILL : FULL;
    game.notice = NULL;
}

void title_screen(void) {
    screen(TITLE);
    game.save_state = save_load(NULL);
    game.row = game.save_state >= READY;
}

void game_init(void) {
    memset(&game, 0, sizeof game);
    game.scene = BOOT;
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
    if (press & (CLEAR | BACK)) screen(EXIT);
    else if (!(press & OK)) select_row(press, TITLE_ROWS);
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
    case TEST_ROW: screen(TEST); break;
    }
}

static bool can_pause(uint8_t scene) {
    return scene == FIELD || scene == TALK || (scene >= COMMAND && scene <= DODGE);
}

static bool valid_resume(void) {
    uint8_t scene = game.resume;
    if (!can_pause(scene)) return false;
    if (scene == COMMAND) return game.resume_row < 4;
    if (scene == TALK || (scene >= ACT && scene <= MERCY)) return game.resume_row < 2;
    return game.resume_row == 0;
}

static void pause_step(uint8_t press) {
    if (!valid_resume()) {
        screen(EXIT);
        return;
    }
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

void game_step(const Input *input) {
    uint8_t keys = input->held, press = input->pressed;
    game.redraw = STILL;
    uint8_t scene = game.scene;
    if (((press & CLEAR) && can_pause(scene)) || ((press & BACK) && scene == COMMAND)) {
        game.resume = scene;
        game.resume_row = game.row;
        screen(PAUSED);
        return;
    }
    switch (scene) {
    case BOOT: title_screen(); break;
    case TITLE: title_step(press); break;
    case TEST:
        if (press & CLEAR) screen(EXIT);
        else if (press & BACK) {
            screen(TITLE);
            game.row = TEST_ROW;
        } else game.redraw = MOTION; /* Live counter and key indicators. */
        break;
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
        /* A simultaneous cancel must not discard unsaved progress. */
        if ((press & (BACK | CLEAR)) || (!game.row && (press & OK))) screen(PAUSED);
        else if (press & OK) title_screen();
        else select_row(press, 2);
        break;
    case ENDING:
        if (press & (OK | BACK | CLEAR)) title_screen();
        break;
    case COMMAND: case ACT: case ITEM: case MERCY:
    case STRIKE: case RESPONSE: case DODGE: case FALLEN:
        battle_step(keys, press);
        break;
    case EXIT: break;
    default: screen(EXIT); break;
    }
}
