#ifndef GAME_H
#define GAME_H

#include <stdbool.h>
#include <stdint.h>
#include "world.h"
#include "dialogue.h"
#include "battle.h"

/* Low four bits match KeypadC group 7. */
enum Key { DOWN = 1, LEFT = 2, RIGHT = 4, UP = 8, OK = 16, BACK = 32, CLEAR = 64 };
enum Scene {
    TITLE, OPTIONS, CREDITS, FIELD, TALK, PAUSED, PACK, LEAVE, ENDING,
    COMMAND, ACT, ITEM, MERCY, STRIKE, RESPONSE, DODGE, FALLEN, QUIT
};
enum Ending { CHORUS, ECHO, SILENCE, WATCH };
enum Dirty { STILL, MOTION, FULL };
enum Setting { INSTANT = 1, GENTLE = 2 };
enum { PATCH_W = 16, PATCH_H = 18 };

typedef struct {
    uint8_t scene, row, redraw, settings, last_keys;
    Player p;
    Dialogue talk;
    uint8_t resume, resume_row, ending, save_state;
    const char *notice;
    /* The field is reconstructed on leaving combat. Its sprite backing
       store is never live while any encounter is running (even paused). */
    union {
        Battle battle;
        uint8_t walking_patch[2 + PATCH_W * PATCH_H];
    };
} Game;

extern Game game;
#define GUARD_TICKS ((game.settings & GENTLE) ? 45 : 30)
void screen(uint8_t scene);
void title_screen(void);
void game_init(uint8_t keys);
void game_step(uint8_t keys);
bool select_row(uint8_t press, uint8_t count);

#endif
