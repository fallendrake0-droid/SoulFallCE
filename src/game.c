#include <string.h>
#include "game.h"
#include "art.h"
#include "save.h"
#include "archive.h"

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
    /* Phase 18: only READY and RECOVERED carry a usable Player, so
       only they light Continue — IO_ERROR must never decode or load. */
    game.row = save_usable(game.save_state);
    /* The pause chain ends at the title: no stale resume target may
       make a later scene injection (for example the journal) look like
       it came from the field route. */
    game.resume = BOOT;
    game.resume_row = 0;
    /* Phase 13: the Glass Song sequence never survives a trip to the
       title, so Continue always restarts it at zero while the sung
       resonance itself stays in the loaded Player. */
    game.shoal_step = 0;
    /* The ending archive is independent of the player checkpoint: read
       it once per title visit, never per frame, and never let it reset
       the Player, the checkpoint or the save state. */
    game.archive_status = archive_load(&game.archive_mask);
}

void game_init(void) {
    memset(&game, 0, sizeof game);
    game.scene = BOOT;
}

/* Navigation, dispatch and resume must agree on the last valid cursor.
   Scenes without a menu always use row zero. The field pause menu has
   six entries since the map arrived (Resume, Map, Items, charm, Save,
   Go to title); the gallery has one row per ending, seven since
   Phase 14. */
static uint8_t last_row(uint8_t scene) {
    static const uint8_t last[EXIT + 1] = {
        [TITLE] = TITLE_ROWS - 1, [OPTIONS] = 2, [TALK] = 1, [PAUSED] = 5,
        [PACK] = ITEMS - 1, [LEAVE] = 1, [COMMAND] = COMMAND_ROWS - 1,
        [ACT] = 1, [ITEM] = ITEMS - 1, [MERCY] = 1, [FALLEN] = 1,
        [GALLERY] = TIDELIGHT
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
        if (save_usable(game.save_state)) {
            /* A loaded game has no facing history: start south, idle. */
            game.facing = SOUTH;
            screen(FIELD);
        } else {
            /* Phase 18: DAMAGED and IO_ERROR speak through the title's
               own status line (draw_title derives both from save_state);
               only genuinely empty storage says "No save yet" here. */
            game.notice = game.save_state == MISSING ? "No save yet" : NULL;
            game.redraw = MOTION;
        }
        break;
    case 2: screen(OPTIONS); break;
    case 3: screen(CREDITS); break;
    case TEST_ROW: screen(TEST); break;
    case GALLERY_ROW: gallery(); break;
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
    /* The journal belongs to the field-only pause chain: it is only
       ever opened from the map, and the map is only ever opened with
       resume == FIELD. A scene injected from a battle, dialogue, test
       pause or title state fails closed here. */
    if (scene == JOURNAL)
        return game.resume == FIELD && game.p.room < ROOM_COUNT &&
               game.p.hp && game.p.hp <= max_hp(&game.p);
    if (scene == FIELD || scene == TALK || scene == RESPONSE) {
        if (game.p.room >= ROOM_COUNT || game.p.charm >= CHARM_COUNT ||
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
    if (scene == ENDING)
        return game.ending < ENDING_COUNT && game.end_origin <= END_GALLERY &&
               (game.end_origin != END_GALLERY || game.gallery_row < ENDING_COUNT);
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

/* Enter the Endings gallery from the title. It needs no save: the
   archive state decides the opening message, and a stale title notice
   ("No save yet") must not follow the player in here. */
void gallery(void) {
    screen(GALLERY);
    if (game.archive_status == ARCHIVE_DAMAGED) game.notice = "Archive damaged";
    else if (game.archive_status == ARCHIVE_IO_ERROR) game.notice = "Archive unavailable";
    else game.notice = NULL;
}

/* The Endings gallery is strictly read-only: it never loads a Player,
   never writes a checkpoint and never starts an encounter. DEL or CLEAR
   returns to the title with the Endings row selected. */
void gallery_step(uint8_t press) {
    if (press & (BACK | CLEAR)) {
        screen(TITLE);
        game.row = GALLERY_ROW;
    } else if (press & OK) {
        /* A locked row explains itself; a broken archive keeps its
           own message instead of any per-row claim. Only an unlocked
           row opens the read-only archived view. */
        if (game.archive_status == ARCHIVE_DAMAGED) {
            game.notice = "Archive damaged";
            game.redraw = MOTION;
        } else if (game.archive_status == ARCHIVE_IO_ERROR) {
            game.notice = "Archive unavailable";
            game.redraw = MOTION;
        } else if (!(game.archive_mask & (uint8_t)(1u << game.row))) {
            game.notice = "Not yet discovered";
            game.redraw = MOTION;
        } else {
            game.ending = game.row; /* CHORUS..TIDELIGHT by row */
            game.end_origin = END_GALLERY;
            game.gallery_row = game.row;
            game.notice = NULL;
            screen(ENDING);
        }
    } else select_row(press);
}

bool game_step(const Input *input) {
    uint8_t keys = input->play.held, press = input_pressed(&input->play);
    game.redraw = STILL;
    uint8_t scene = game.scene;
    if (!valid_scene(scene, game.row) ||
        ((scene == ATLAS || scene == JOURNAL ||
          (scene >= PAUSED && scene <= LEAVE)) &&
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
            if (game.row == 0) {
                game.settings ^= INSTANT;
            } else {
                /* Three-state Tide selector. One press event performs
                   at most one transition: a simultaneous forward key
                   (2nd/ENTER/RIGHT) wins over LEFT, so opposing keys
                   can never advance the mode twice. */
                uint8_t tide = game.settings & (GENTLE | TEMPEST);
                if (press & (OK | RIGHT))
                    tide = tide == 0 ? GENTLE : tide == GENTLE ? TEMPEST : 0;
                else
                    tide = tide == 0 ? TEMPEST : tide == TEMPEST ? GENTLE : 0;
                game.settings = (uint8_t)((game.settings & ~(GENTLE | TEMPEST)) | tide);
            }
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
           Map row selected; 2nd/ENTER opens the Field Journal. Nothing
           else moves the cursor or the game. */
        if (press & (BACK | CLEAR)) {
            screen(PAUSED);
            game.row = 1;
        } else if (press & OK) {
            screen(JOURNAL);
        }
        break;
    case JOURNAL:
        /* Read-only overview: DEL or CLEAR returns to the map. It has
           no cursor, no input and no side effects of its own. */
        if (press & (BACK | CLEAR)) screen(ATLAS);
        break;
    case ENDING:
        if (press & (OK | BACK | CLEAR)) {
            if (game.end_origin == END_GALLERY) {
                /* An archived ending returns to its gallery row. */
                screen(GALLERY);
                game.row = game.gallery_row < ENDING_COUNT ? game.gallery_row : 0;
            } else if (press & BACK && !game.end_stored) {
                /* DEL retries the failed write in place; 2nd and CLEAR
                   leave without claiming the ending was archived. */
                game.end_stored = archive_record(game.ending, &game.archive_mask);
                if (game.end_stored)
                    game.archive_status = archive_load(&game.archive_mask);
                game.redraw = MOTION; /* repaints the whole screen */
            } else title_screen();
        }
        break;
    case GALLERY:
        /* No pause menu: this scene holds no player state. */
        gallery_step(press);
        break;
    case COMMAND: case ACT: case ITEM: case MERCY:
    case STRIKE: case RESPONSE: case DODGE: case FALLEN:
        battle_step(keys, press);
        break;
    case EXIT: break;
    }
    return true;
}
