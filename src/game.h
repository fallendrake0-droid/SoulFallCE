#ifndef GAME_H
#define GAME_H

#include <stdbool.h>
#include <stdint.h>
#include "input.h"
#include "world.h"
#include "dialogue.h"
#include "battle.h"

enum Scene {
    BOOT, TITLE, TEST, OPTIONS, CREDITS, FIELD, TALK, PAUSED, PACK, LEAVE, ENDING,
    COMMAND, ACT, ITEM, MERCY, STRIKE, RESPONSE, DODGE, FALLEN, ATLAS, GALLERY,
    JOURNAL, EXIT
};
/* Title menu rows. The Endings row is the archive view and needs no save. */
enum { TEST_ROW = 4, GALLERY_ROW = 5, TITLE_ROWS = 6 };
/* Numeric ids double as gallery rows and archive bits 0..5. DAYBREAK
   is the secret sixth ending (Phase 11) and TIDELIGHT the seventh
   (Phase 14): ids 0..5 and their meanings are unchanged, ENDING_COUNT
   is the exclusive bound everywhere, and nothing may hardcode
   REMEMBRANCE or DAYBREAK as the last id. */
enum Ending { CHORUS, ECHO, SILENCE, WATCH, REMEMBRANCE, DAYBREAK,
              TIDELIGHT, ENDING_COUNT };
/* Where the current ENDING view came from. A live ending keeps the live
   Player statistics; an archived one is strictly read-only and renders
   from the archived neutral presentation instead. */
enum EndingOrigin { END_LIVE, END_GALLERY };
enum Dirty { STILL, MOTION, FULL };
enum Setting { INSTANT = 1, GENTLE = 2, TEMPEST = 4 };
enum { PATCH_W = 16, PATCH_H = 18 };

/* Only the old drawing coordinates, never a second simulation or image.
   Two pages of these still fit in the unused end of the walking patch. */
typedef struct { uint8_t x, y; } Position;
typedef struct {
    Position soul, shots[SHOT_LIMIT];
    uint8_t count, time, hp;
    bool guarded;
} Trail;

typedef struct {
    uint8_t scene, row, redraw, settings;
    /* Transient presentation of the player: facing (an enum Direction)
       and the walk-cycle counter. Both live outside Player so the save
       format keeps its exact 12 bytes; they are never persisted and any
       load starts facing south with the animation idle. */
    uint8_t facing, walk;
    /* Phase 13: the transient Glass Song sequence counter (0 = waiting
       for Keel, 1 = Keel lit, 2 = Lantern lit). It lives outside
       Player like facing/walk: never saved, reset by new_game, the
       title, Continue and every room crossing, and safe to read on any
       scene because every writer bounds it to 0..2. */
    uint8_t shoal_step;
    Player p;
    Dialogue talk;
    uint8_t resume, resume_row, ending, save_state;
    /* Ending archive, loaded once per title visit and never touched by
       Player, checkpoints or new games: the verified mask, its status
       (enum ArchiveStatus), where the current ending came from, whether
       its write succeeded, and the gallery row to return to. */
    uint8_t archive_status, archive_mask, end_origin, end_stored, gallery_row;
    const char *notice;
    /* The field is reconstructed on leaving combat. Its sprite backing
       store is never live while any encounter is running (even paused). */
    union {
        struct {
            Battle battle;
            union {
                Trail trail[2];
                uint8_t marker[2];
            };
        };
        uint8_t walking_patch[2 + PATCH_W * PATCH_H];
    };
} Game;

extern Game game;
/* The Tide selector only ever produces GENTLE or TEMPEST alone (or
   neither, for Standard). If both bits ever arrive from corrupt input,
   Gentle wins and Tempest never stacks on top of it. */
#define TEMPEST_ON ((game.settings & TEMPEST) && !(game.settings & GENTLE))
#define GUARD_TICKS ((game.settings & GENTLE) ? 45 : TEMPEST_ON ? 20 : 30)
void screen(uint8_t scene);
void title_screen(void);
void game_init(void);
/* False signals a rejected state, not a user-requested EXIT. */
bool game_step(const Input *input);
bool select_row(uint8_t press);
void gallery(void);
void gallery_step(uint8_t press);

#endif
