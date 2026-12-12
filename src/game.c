#include <string.h>
#include "game.h"
#include "art.h"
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
    /* Every scene change ends the walk cycle, so re-entering the field
       always starts the animation from its idle pose. */
    game.walk = 0;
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

/* Navigation, dispatch and resume must agree on the last valid cursor.
   Scenes without a menu always use row zero. The field pause menu has
   six entries since the map arrived (Resume, Map, Items, charm, Save,
   Go to title). */
static uint8_t last_row(uint8_t scene) {
    static const uint8_t last[EXIT + 1] = {
        [TITLE] = TITLE_ROWS - 1, [OPTIONS] = 2, [TALK] = 1, [PAUSED] = 5,
        [PACK] = ITEMS - 1, [LEAVE] = 1, [COMMAND] = COMMAND_ROWS - 1,
        [ACT] = 1, [ITEM] = ITEMS - 1, [MERCY] = 1, [FALLEN] = 1
    };
    if (scene == PAUSED && game.resume != FIELD) return game.resume == TEST ? 0 : 1;
    if (scene == TALK && (!game.talk.choice || game.talk.shown != game.talk.length)) return 0;
    return last[scene];
}

bool select_row(uint8_t press) {
    if (!(press & ARROWS) || game.scene >= EXIT) return false;
    uint8_t last = last_row(game.scene);
    if (press & (UP | LEFT)) game.row = game.row ? game.row - 1 : last;
    else game.row = game.row == last ? 0 : game.row + 1;
    game.notice = NULL;
    game.redraw = MOTION;
    return true;
}

static void title_step(uint8_t press) {
    if (press & (CLEAR | BACK)) screen(EXIT);
    else if (!(press & OK)) select_row(press);
    else switch (game.row) {
    case 0: new_game(); introduction(); break;
    case 1:
        game.save_state = save_load(&game.p);
        if (game.save_state >= READY) {
            /* A loaded game has no facing history: start south, idle. */
            game.facing = SOUTH;
            screen(FIELD);
        } else {
            game.notice = game.save_state == DAMAGED ? "Save damaged" : "No save yet";
            game.redraw = MOTION;
        }
        break;
    case 2: screen(OPTIONS); break;
    case 3: screen(CREDITS); break;
    case TEST_ROW: screen(TEST); break;
    }
}

static void test_step(const Input *input) {
    uint8_t press = input_pressed(&input->play);
    if (press & CLEAR) screen(EXIT);
    else if (press & BACK) {
        screen(TITLE);
        game.row = TEST_ROW;
    } else if (input_pressed(&input->aux) & AUX_MODE) {
        game.resume = TEST;
        game.resume_row = 0;
        screen(game.scene == TEST ? PAUSED : TEST);
        game.redraw = MOTION; /* Same panel on both sides of the transition. */
    } else if (game.scene == TEST || (input->play.changed & (ARROWS | OK))) {
        game.redraw = MOTION; /* While paused, only key lights can change. */
    }
}

static bool can_pause(uint8_t scene) {
    return scene == FIELD || scene == TALK || (scene >= COMMAND && scene <= DODGE);
}

static bool valid_scene(uint8_t scene, uint8_t row) {
    if (scene > EXIT || (row && row > last_row(scene))) return false;
    /* Resume draws immediately, before the restored scene's next update.
       Bound the HP bar, the walker patch and the 2x face before NoClip.
       TALK may repaint the field and RESPONSE can return directly to it. */
    if (scene == FIELD || scene == TALK || (scene >= COMMAND && scene <= DODGE)) {
        if (!game.p.hp || game.p.hp > max_hp(&game.p)) return false;
    }
    if (scene == FIELD || scene == TALK || scene == RESPONSE) {
        if (game.p.room >= ROOM_COUNT || game.p.charm > LENS ||
            game.p.x < 8 || game.p.x > 248 || game.p.y < 8 || game.p.y > 152) return false;
        if (scene == FIELD) return true;
        if (!game.talk.page || game.talk.shown > game.talk.length) return false;
        if (scene == TALK) {
            uint8_t face = game.talk.face;
            return game.talk.speaker && game.talk.choice <= FINAL &&
                   (face == LIGHT || (face >= SIGN && face < ART_COUNT));
        }
    }
    if (scene >= COMMAND && scene <= FALLEN) return battle_ready(scene);
    if (scene == ENDING) return game.ending <= WATCH;
    return true;
}

static bool valid_resume(uint8_t scene) {
    if (game.resume == TEST) return scene == PAUSED && !game.resume_row;
    if (scene == PACK && game.resume != FIELD) return false;
    return can_pause(game.resume) && valid_scene(game.resume, game.resume_row);
}

static void pause_step(uint8_t press) {
    bool field = game.resume == FIELD;
    if ((press & (BACK | CLEAR)) || (!game.row && (press & OK))) {
        screen(game.resume);
        game.row = game.resume_row;
    } else if (!(press & OK)) select_row(press);
    else if (!field || game.row == 5) screen(LEAVE);
    else if (game.row == 1) screen(ATLAS); /* the world map, field only */
    else if (game.row == 2) screen(PACK);
    else if (game.row == 3) {
        switch_charm();
        game.redraw = MOTION;
    } else {
        game.notice = save_write(&game.p) ? "Saved" : "Save failed - check RAM";
        game.redraw = MOTION;
    }
}

bool game_step(const Input *input) {
    uint8_t keys = input->play.held, press = input_pressed(&input->play);
    game.redraw = STILL;
    uint8_t scene = game.scene;
    if (!valid_scene(scene, game.row) ||
        ((scene == ATLAS || (scene >= PAUSED && scene <= LEAVE)) &&
         !valid_resume(scene))) {
        screen(EXIT);
        return false;
    }
    if (((press & CLEAR) && can_pause(scene)) || ((press & BACK) && scene == COMMAND)) {
        game.resume = scene;
        game.resume_row = game.row;
        screen(PAUSED);
        return true;
    }
    switch (scene) {
    case BOOT: title_screen(); break;
    case TITLE: title_step(press); break;
    case TEST: test_step(input); break;
    case OPTIONS:
        if ((press & (BACK | CLEAR)) || (game.row == 2 && (press & OK))) {
            screen(TITLE);
            game.row = 2;
        } else if (game.row != 2 && (press & (OK | LEFT | RIGHT))) {
            game.settings ^= game.row ? GENTLE : INSTANT;
            game.redraw = MOTION;
        } else select_row(press & (UP | DOWN));
        break;
    case CREDITS:
        if (press & (OK | BACK | CLEAR)) {
            screen(TITLE);
            game.row = 3;
        }
        break;
    case FIELD: world_step(keys, press); break;
    case TALK: talk_step(press); break;
    case PAUSED:
        if (game.resume == TEST) test_step(input);
        else pause_step(press);
        break;
    case PACK:
        if (press & (BACK | CLEAR)) {
            screen(PAUSED);
            game.row = 2;
        } else if (press & OK) {
            game.notice = use_item(game.row) ? "Restored HP" :
                          game.p.stock[game.row] ? "HP already full" : "None left";
            game.redraw = MOTION;
        } else select_row(press);
        break;
    case LEAVE:
        /* A simultaneous cancel must not discard unsaved progress. */
        if ((press & (BACK | CLEAR)) || (!game.row && (press & OK))) screen(PAUSED);
        else if (press & OK) title_screen();
        else select_row(press);
        break;
    case ATLAS:
        /* Read-only: DEL or CLEAR returns to the pause menu with the
           Map row selected. Nothing else moves the cursor or the game. */
        if (press & (BACK | CLEAR)) {
            screen(PAUSED);
            game.row = 1;
        }
        break;
    case ENDING:
        if (press & (OK | BACK | CLEAR)) title_screen();
        break;
    case COMMAND: case ACT: case ITEM: case MERCY:
    case STRIKE: case RESPONSE: case DODGE: case FALLEN:
        battle_step(keys, press);
        break;
    case EXIT: break;
    }
    return true;
}
