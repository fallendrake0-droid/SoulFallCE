#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "save.h"
#include "archive.h"
#include "art.h"

void test_save(void);
void test_archive(void);
void harness_selftest(void);
void checkpoint_serial_matrix(void);
void checkpoint_torn_writes(void);
void archive_torn_writes(void);
void slot_failure_matrix(void);
void archive_serial_matrix(void);
void player_validation_sweep(void);
void restart_recovery(void);
void api_contract(void);
void checkpoint_archive_independence(void);
void storage_status_ui(void);
void test_engine(void);
void shoal_save(void);
void resonance_save(void);
void tidelight_archive(void);

static void step(uint8_t keys) {
    static Input input;
    input_update(&input.play, keys);
    assert(game_step(&input));
}

static void tap(uint8_t key) {
    step(key);
    step(0);
}

static void menus(void) {
    game_init();
    step(ENTER);
    assert(game.scene == TITLE && game.redraw == FULL);
    step(ENTER); /* ENTER used to launch must not start a new game. */
    assert(game.scene == TITLE && game.redraw == STILL);
    step(DOWN);
    for (int i = 0; i < 30; ++i) step(DOWN);
    assert(game.row == 1 && game.redraw == STILL);
    tap(OK);
    assert(game.scene == TITLE && game.notice && game.save_state == MISSING);
    tap(DOWN); tap(OK); tap(RIGHT); tap(DOWN); tap(OK);
    assert(game.scene == OPTIONS && game.settings == (INSTANT | GENTLE));
    tap(BACK); tap(DOWN); tap(OK);
    assert(game.scene == CREDITS);
    tap(OK); tap(DOWN);
    assert(game.scene == TITLE && game.row == TEST_ROW);
    tap(DOWN);
    assert(game.scene == TITLE && game.row == GALLERY_ROW);
    tap(DOWN);
    assert(game.scene == TITLE && !game.row);
    game.settings = 0;
    tap(OK);
    assert(game.scene == TALK && game.talk.shown < game.talk.length);
    const char *page = game.talk.page;
    uint8_t shown = game.talk.shown;
    tap(CLEAR);
    assert(game.scene == PAUSED && game.talk.shown == shown);
    tap(BACK);
    assert(game.scene == TALK && game.talk.page == page && game.talk.shown == shown + 2);
    tap(OK);
    assert(game.talk.shown == game.talk.length);
    tap(OK);
    assert(game.scene == TALK && game.talk.page != page);
    for (int i = 0; i < 100; ++i) step(0);
    tap(OK);
    assert(game.scene == FIELD);
    for (int i = 0; i < 120; ++i) step(LEFT);
    assert(game.p.x == 8 && game.p.room == BEACH);
    for (int i = 0; i < 80; ++i) step(UP | LEFT);
    assert(game.p.x == 8 && game.p.y == 54); /* water, plus footprint */
    step(0);
    tap(CLEAR); tap(UP); tap(OK); tap(BACK);
    assert(game.scene == PAUSED);
    tap(UP); tap(OK); tap(DOWN); tap(OK);
    assert(game.scene == TITLE);
    puts("ok: startup key, menus, held inputs, dialogue reveal/skip, collision");
}

/* Phase 6: the six-row title, the Endings gallery, locked versus
   unlocked rows, and the archived ending view's read-only return. The
   archive seeds itself through the real API; the Player is never
   touched by anything in here. */
static void gallery_test(void) {
    uint8_t mask = 0;
    game_init();
    step(ENTER);
    assert(game.scene == TITLE && game.redraw == FULL);
    assert(TITLE_ROWS == 6 && GALLERY_ROW == 5 && TEST_ROW == 4);

    /* Wrap both ways across six rows; row 4 stays Engine test. */
    tap(UP);
    assert(game.row == GALLERY_ROW);
    tap(UP);
    assert(game.row == TEST_ROW);
    tap(DOWN);
    assert(game.row == GALLERY_ROW);
    tap(DOWN);
    assert(game.row == 0);

    /* Row 5 opens the gallery with no save required. */
    for (int i = 0; i < 5; ++i) tap(DOWN);
    assert(game.row == GALLERY_ROW);
    tap(OK);
    assert(game.scene == GALLERY && game.row == 0);
    Player untouched = game.p;
    uint8_t resume = game.resume;
    tap(DOWN);
    tap(OK); /* ECHO is locked on an empty archive */
    assert(game.scene == GALLERY && game.notice &&
           !strcmp(game.notice, "Not yet discovered"));
    tap(DOWN); tap(DOWN);
    assert(game.row == 3);
    tap(DOWN);
    assert(game.row == 4); /* Phase 8: the fifth ending row */
    tap(DOWN);
    assert(game.row == 5); /* Phase 11: the sixth ending row */
    tap(DOWN);
    assert(game.row == 6); /* Phase 14: the seventh ending row */
    tap(DOWN);
    assert(game.row == 0); /* wraps within the gallery */
    tap(BACK);
    assert(game.scene == TITLE && game.row == GALLERY_ROW);
    assert(!memcmp(&untouched, &game.p, sizeof untouched));
    assert(game.resume == resume);

    /* Seed two endings through the real API; the title reads the mask
       back on entry and new games never clear it. */
    assert(archive_record(CHORUS, &mask));
    assert(archive_record(SILENCE, &mask));
    title_screen();
    assert(game.archive_status <= ARCHIVE_RECOVERED);
    assert((game.archive_mask & ARCHIVE_VALID_MASK) == (BIT(CHORUS) | BIT(SILENCE)));
    new_game();
    /* new_game() enters the field but never clears the archive. */
    assert((game.archive_mask & ARCHIVE_VALID_MASK) == (BIT(CHORUS) | BIT(SILENCE)));
    untouched = game.p;
    title_screen();
    for (int i = 0; i < 5; ++i) tap(DOWN);
    tap(OK);
    assert(game.scene == GALLERY);

    /* Unlocked row 0 opens the archived CHORUS view, returns to its
       own gallery row, and never writes one byte of Player state. */
    tap(OK);
    assert(game.scene == ENDING && game.ending == CHORUS &&
           game.end_origin == END_GALLERY && game.gallery_row == 0);
    assert(!memcmp(&untouched, &game.p, sizeof untouched));
    tap(BACK);
    assert(game.scene == GALLERY && game.row == 0);
    assert(!memcmp(&untouched, &game.p, sizeof untouched));

    /* Locked row 1 refuses with the notice, still on the gallery. */
    tap(DOWN);
    tap(OK);
    assert(game.scene == GALLERY && game.notice &&
           !strcmp(game.notice, "Not yet discovered"));

    /* Unlocked row 2 opens SILENCE; CLEAR returns to row 2. */
    tap(DOWN);
    tap(OK);
    assert(game.scene == ENDING && game.ending == SILENCE &&
           game.end_origin == END_GALLERY && game.gallery_row == 2);
    assert(!memcmp(&untouched, &game.p, sizeof untouched));
    tap(CLEAR);
    assert(game.scene == GALLERY && game.row == 2);

    /* Locked row 3 refuses too; DEL leaves to the Endings row. */
    tap(DOWN);
    tap(OK);
    assert(game.scene == GALLERY && game.notice);
    tap(BACK);
    assert(game.scene == TITLE && game.row == GALLERY_ROW);

    /* A live ending whose write failed: DEL retries in place, and only
       a successful retry leaves the screen archived. Inject the failed
       state directly; the storage side is covered in test_archive. */
    game.scene = ENDING;
    game.row = 0;
    game.ending = ECHO;
    game.end_origin = END_LIVE;
    game.end_stored = 0;
    game.redraw = FULL;
    assert(!(game.archive_mask & BIT(ECHO)));
    tap(BACK);
    assert(game.scene == ENDING && game.end_stored);
    assert(game.archive_mask & BIT(ECHO));
    tap(BACK);
    assert(game.scene == TITLE);

    /* An invalid gallery cursor fails closed: the gallery has seven
       rows (0..6) since Phase 14, so ENDING_COUNT is the first
       impossible cursor. */
    game.scene = GALLERY;
    game.row = ENDING_COUNT;
    game.redraw = FULL;
    Input quiet = {0};
    assert(!game_step(&quiet)); /* invalid cursor fails closed */
    assert(game.scene == EXIT);

    /* An invalid ending id is rejected before any view. Ids 0..6 all
       belong to an ending, so ENDING_COUNT is the first impossible
       one. */
    game.scene = ENDING;
    game.row = 0;
    game.ending = ENDING_COUNT;
    game.end_origin = END_LIVE;
    game.redraw = FULL;
    assert(!game_step(&quiet)); /* bad ending id fails closed */
    assert(game.scene == EXIT);

    game_init();
    puts("ok: six-row title, six-row gallery locks and notices, archived view read-only, fail-closed cursors");
}

/* Phase 7: the Field Journal route (pause -> map -> journal -> back),
   its fail-closed scene guards, the pure progress helpers, and the
   read-only promise: every byte of Player, all pause targets and the
   ending archive survive the round trip untouched. */
static void journal_test(void) {
    Input quiet = {0};
    game_init();
    new_game();
    Player untouched = game.p;
    assert(JOURNAL + 1 == EXIT);

    /* The map opens only from the field pause menu, row 1. */
    tap(CLEAR);
    assert(game.scene == PAUSED && game.row == 0 && game.resume == FIELD);
    tap(DOWN);
    assert(game.row == 1);
    tap(OK);
    assert(game.scene == ATLAS);

    /* 2nd/ENTER on the map opens the journal; DEL returns to the map
       with neither the Player nor the resume targets touched. */
    uint8_t resume = game.resume, resume_row = game.resume_row;
    tap(OK);
    assert(game.scene == JOURNAL && game.row == 0);
    assert(game.resume == resume && game.resume_row == resume_row);
    assert(!memcmp(&untouched, &game.p, sizeof untouched));
    tap(BACK);
    assert(game.scene == ATLAS);

    /* CLEAR also closes the journal, back to the map. */
    tap(OK);
    assert(game.scene == JOURNAL);
    tap(CLEAR);
    assert(game.scene == ATLAS);

    /* DEL and CLEAR from the map both return to the pause menu with
       the Map row still selected. */
    tap(BACK);
    assert(game.scene == PAUSED && game.row == 1);
    tap(OK);
    assert(game.scene == ATLAS);
    tap(CLEAR);
    assert(game.scene == PAUSED && game.row == 1);

    /* Resume keeps its semantics: UP then 2nd continues the adventure. */
    tap(UP);
    assert(game.row == 0);
    tap(OK);
    assert(game.scene == FIELD && game.resume == FIELD && game.resume_row == 0);

    /* Repeated open/close cycles change no progress at all. */
    for (int i = 0; i < 3; ++i) {
        tap(CLEAR); tap(DOWN); tap(OK); /* pause -> map */
        tap(OK);                        /* journal */
        tap(BACK);                      /* map */
        tap(BACK);                      /* pause, Map row */
        tap(UP); tap(OK);               /* resume */
        assert(game.scene == FIELD);
        assert(!memcmp(&untouched, &game.p, sizeof untouched));
    }

    /* The journal never touches the ending archive. */
    game.archive_status = ARCHIVE_READY;
    game.archive_mask = BIT(CHORUS);
    tap(CLEAR); tap(DOWN); tap(OK); tap(OK);
    assert(game.scene == JOURNAL);
    tap(BACK); tap(BACK); tap(UP); tap(OK);
    assert(game.scene == FIELD);
    assert(game.archive_status == ARCHIVE_READY && game.archive_mask == BIT(CHORUS));

    /* A journal with an empty archive opens all the same. */
    game.archive_status = ARCHIVE_MISSING;
    game.archive_mask = 0;
    tap(CLEAR); tap(DOWN); tap(OK); tap(OK);
    assert(game.scene == JOURNAL && game.archive_status == ARCHIVE_MISSING);
    tap(BACK); tap(BACK); tap(UP); tap(OK);
    assert(game.scene == FIELD);

    /* Scene guards: no route from the title, dialogue pause, battle
       pause or engine-test pause can reach the journal, and a bad
       journal cursor fails closed. */
    game_init();
    step(ENTER); /* title, resume chain cleared at title entry */
    assert(game.scene == TITLE && game.resume == BOOT);
    game.scene = JOURNAL;
    game.row = 0;
    assert(!game_step(&quiet) && game.scene == EXIT);

    game_init();
    new_game();
    game.resume = TALK;
    game.scene = JOURNAL;
    assert(!game_step(&quiet) && game.scene == EXIT);

    game_init();
    new_game();
    game.resume = COMMAND;
    game.scene = JOURNAL;
    assert(!game_step(&quiet) && game.scene == EXIT);

    game_init();
    new_game();
    game.resume = TEST;
    game.scene = JOURNAL;
    assert(!game_step(&quiet) && game.scene == EXIT);

    game_init();
    new_game();
    game.scene = JOURNAL;
    game.row = 1;
    assert(!game_step(&quiet) && game.scene == EXIT);

    /* Returning to the title ends the pause chain, so a stale field
       resume can never resurrect the journal from the title. */
    game_init();
    new_game();
    tap(CLEAR);
    assert(game.resume == FIELD);
    for (int i = 0; i < 5; ++i) tap(DOWN);
    assert(game.row == 5);
    tap(OK);
    assert(game.scene == LEAVE);
    tap(DOWN); tap(OK);
    assert(game.scene == TITLE && game.resume == BOOT);
    game.scene = JOURNAL;
    game.row = 0;
    assert(!game_step(&quiet) && game.scene == EXIT);

    /* Pure helpers: keeper states agree with cleared/spared, and the
       spared test wins because a spared keeper is also cleared. */
    Player p;
    memset(&p, 0, sizeof p);
    assert(journal_keeper_state(&p, CLACK) == JOURNAL_UNRESOLVED);
    p.cleared = BIT(CLACK);
    assert(journal_keeper_state(&p, CLACK) == JOURNAL_DEFEATED);
    p.spared = BIT(CLACK);
    assert(journal_keeper_state(&p, CLACK) == JOURNAL_SPARED);
    p.cleared = 0;
    p.spared = ALL_KEEPERS;
    for (uint8_t k = 0; k < KEEPERS; ++k)
        assert(journal_keeper_state(&p, k) == JOURNAL_SPARED);
    p.spared = 0;
    p.cleared = ALL_KEEPERS | 0xe0; /* invalid extra bits are ignored. */
    for (uint8_t k = 0; k < KEEPERS; ++k)
        assert(journal_keeper_state(&p, k) == JOURNAL_DEFEATED);
    assert(journal_keeper_state(&p, KEEPERS) == JOURNAL_UNKNOWN);
    assert(journal_keeper_state(&p, UINT8_MAX) == JOURNAL_UNKNOWN);
    assert(journal_keeper_state(NULL, CLACK) == JOURNAL_UNKNOWN);
    assert(journal_cache_count(NULL) == 0);

    /* All 16 cache combinations, first clean and then with every
       invalid extra bit set: only CACHE_ROOMS may count. */
    static const uint8_t cache_rooms[4] = {BEACH, LOCKS, GROTTO, STAIR};
    for (uint8_t m = 0; m < 16; ++m) {
        uint8_t bits = 0, expect = 0;
        for (uint8_t i = 0; i < 4; ++i)
            if (m & (1u << i)) {
                bits |= (uint8_t)BIT(cache_rooms[i]);
                ++expect;
            }
        p.progress = bits;
        assert(journal_cache_count(&p) == expect);
        /* Bits 2, 3, 6 are the echoes and bit 7 is reserved: none of
           them may ever inflate the cache total. */
        p.progress = (uint8_t)(bits | 0xcc);
        assert(journal_cache_count(&p) == expect);
    }

    /* Phase 8: the echo helpers. All eight flag combinations count
       exactly, caches and echoes never mix, and every invalid input
       fails safe. */
    static const uint8_t mbits[3] = {MEMORY_KEEL, MEMORY_LANTERN, MEMORY_DAWN};
    assert(journal_memory_count(NULL) == 0);
    assert(room_memory_bit(ROOM_COUNT) == 0);
    assert(room_memory_bit(UINT8_MAX) == 0);
    assert(room_memory_bit(BEACH) == MEMORY_KEEL);
    assert(room_memory_bit(QUAY) == MEMORY_LANTERN);
    assert(room_memory_bit(GROTTO) == MEMORY_DAWN);
    for (uint8_t m = 0; m < 8; ++m) {
        uint8_t bits = 0, expect = 0;
        for (uint8_t i = 0; i < 3; ++i)
            if (m & (1u << i)) {
                bits |= mbits[i];
                ++expect;
            }
        memset(&p, 0, sizeof p);
        p.progress = bits;
        assert(journal_memory_count(&p) == expect);
        assert(journal_cache_count(&p) == 0); /* echoes never count as caches */
        p.progress = (uint8_t)(bits | 0x33);  /* all four cache bits too */
        assert(journal_memory_count(&p) == expect);
        assert(journal_cache_count(&p) == 4);
        p.progress = (uint8_t)(bits | 0x80);  /* reserved bit 7 ignored */
        assert(journal_memory_count(&p) == expect);
    }

    game_init();
    puts("ok: journal route, scene guards, helpers and read-only progress");
}

static void text_limits(void) {
    /* Exercise the byte counters without drawing a deliberately oversized
       test string. Real pages are hand-broken to fit the three-line box. */
    char script[UINT8_MAX + 4];
    memset(script, 'a', UINT8_MAX);
    memcpy(script + UINT8_MAX, "\f!", 3);
    game.settings = 0;
    begin_text(script);
    for (int i = 0; i < 128; ++i) assert(!step_text(0));
    assert(game.talk.shown == UINT8_MAX);
    assert(!step_text(OK) && game.talk.length == 1 && *game.talk.page == '!');
    assert(!step_text(OK) && step_text(OK));
    /* No page break: an extra character must not wrap length to zero,
       make the scan loop forever or lose the first byte of the next page. */
    memcpy(script + UINT8_MAX, "!?", 3);
    game.settings = INSTANT;
    begin_text(script);
    assert(game.talk.shown == UINT8_MAX);
    assert(!step_text(OK) && game.talk.length == 2 && !strcmp(game.talk.page, "!?"));
    assert(step_text(OK));
    game.settings = 0;
    puts("ok: maximum-length text, final reveal tick and page boundaries");
}

static void geometry(void) {
    for (int r = 0; r < ROOM_COUNT; ++r) {
        const Room *room = &rooms[r];
        bool solid[160] = {false};
        bool memory_seen = false;
        for (const Stamp *s = room->map; s->kind; ++s) {
            assert(TILE_X(s) + TILE_W(s) <= 256 && TILE_Y(s) + TILE_H(s) <= 160);
            /* Fragments are glow, not scenery: they are never solid and
               never obstruct a route (Phase 8). */
            if (s->kind == MEMORY) {
                memory_seen = true;
                continue;
            }
            for (int y = 0; y < TILE_H(s); y += 16) {
                for (int x = 0; x < TILE_W(s); x += 16) {
                    uint8_t i = s->pos + y + x / 16;
                    assert(!solid[i]);
                    solid[i] = true;
                }
            }
        }
        /* The three fragment rooms hold one each, walkable in place. */
        assert(memory_seen == (room == &rooms[BEACH] || room == &rooms[QUAY] ||
                               room == &rooms[GROTTO]));
        for (int i = 0; i < 160; ++i)
            assert(can_stand(r, (i % 16) * 16 + 8, i / 16 * 16 + 8) != solid[i]);
        if (memory_seen) {
            const Stamp *m = room->map;
            while (m->kind != MEMORY) ++m;
            assert(can_stand(r, TILE_X(m) + 8, TILE_Y(m) + 8));
        }
        for (int d = 0; d < 4; ++d) {
            uint8_t dst = room->exit[d];
            if (dst == SEALED) continue;
            assert(dst < ROOM_COUNT && rooms[dst].exit[d ^ 1] == r);
            for (int i = -11; i <= 11; ++i) {
                assert(can_stand(r, d == WEST ? 8 : d == EAST ? 248 : 128 + i,
                                 d == NORTH ? 8 : d == SOUTH ? 152 : 80 + i));
            }
        }
    }
    puts("ok: all map rectangles, solid tiles, reciprocal and unobstructed doorways");
}

/* Solve each room on the host, then actually walk the route with arrow
   inputs, eight two-pixel steps per tile. No position edits or unlocks. */
static void walk_to(int tile) {
    static const uint8_t keys[] = {LEFT, RIGHT, UP, DOWN};
    static const int diff[] = {-1, 1, -16, 16};
    int tx, ty;
    assert(game.scene == FIELD);
    if (tile >= EXIT_W) {
        tx = tile == EXIT_W ? -1 : tile == EXIT_E ? 16 : 7;
        ty = tile == EXIT_N ? -1 : tile == EXIT_S ? 10 : 4;
    } else {
        const Stamp *s = rooms[game.p.room].map;
        while (s->kind && s->kind != tile) ++s;
        assert(s->kind);
        tx = TILE_X(s) / 16; ty = TILE_Y(s) / 16;
    }
    uint8_t route[160], came[160] = {0}, queue[160];
    int head = 0, tail = 0, n = 0;
    int origin = game.p.y / 16 * 16 + game.p.x / 16;
    assert((game.p.x & 15) == 8 && (game.p.y & 15) == 8);
    queue[tail++] = origin;
    came[origin] = 5;
    for (;;) {
        assert(head < tail);
        int pos = queue[head++];
        if (abs(pos % 16 - tx) + abs(pos / 16 - ty) == 1) {
            while (pos != origin) {
                int d = came[pos] - 1;
                route[n++] = d;
                pos -= diff[d];
            }
            break;
        }
        for (int d = 0; d < 4; ++d) {
            int next = pos + diff[d];
            if (next < 0 || next >= 160 || came[next] || abs(next % 16 - pos % 16) > 1) continue;
            if (!can_stand(game.p.room, next % 16 * 16 + 8, next / 16 * 16 + 8)) continue;
            queue[tail++] = next;
            came[next] = d + 1;
        }
    }
    while (n) {
        int d = route[--n];
        for (int t = 0; t < 8; ++t) {
            step(keys[d]);
            assert(game.redraw == MOTION && can_stand(game.p.room, game.p.x, game.p.y));
        }
    }
    step(0);
    assert(nearby() == tile && target_name(tile) && objective());
}

static void visit(uint8_t tile) {
    walk_to(tile);
    tap(OK);
    while (game.scene == TALK && !game.talk.choice) tap(OK);
}

static void door(uint8_t tile, uint8_t destination) {
    static const uint8_t keys[] = {LEFT, RIGHT, UP, DOWN};
    walk_to(tile);
    tap(keys[tile - EXIT_W]);
    assert(game.p.room == destination && can_stand(destination, game.p.x, game.p.y));
    /* The player faces the direction of travel across the doorway. */
    assert(game.facing == tile - EXIT_W && !game.walk);
}

/* Phase 4: facing, the walk cycle, diagonal pacing, wall sliding, the
   explicit doorway result and transient facing on load. */
static void movement(void) {
    game_init();
    new_game();
    assert(game.scene == FIELD && game.facing == SOUTH && !game.walk);
    /* Cardinal steps are two pixels and set the facing; idling keeps the
       facing and stops the walk cycle. */
    step(RIGHT);
    assert(game.p.x == 42 && game.p.y == 80 && game.facing == EAST && game.walk == 1);
    step(0);
    assert(game.p.x == 42 && game.facing == EAST && !game.walk);
    step(UP);
    assert(game.p.y == 78 && game.facing == NORTH && game.walk == 1);
    step(LEFT);
    assert(game.p.x == 40 && game.facing == WEST);
    step(DOWN);
    assert(game.p.y == 80 && game.facing == SOUTH && game.walk == 3);
    /* Opposing keys cancel their own axis and never move the player. */
    step(LEFT | RIGHT);
    assert(game.p.x == 40 && game.p.y == 80 && game.facing == SOUTH && !game.walk);
    step(LEFT | RIGHT | UP);
    assert(game.p.x == 40 && game.p.y == 78 && game.facing == NORTH && game.walk == 1);
    step(UP | DOWN | RIGHT);
    assert(game.p.x == 42 && game.p.y == 78 && game.facing == EAST && game.walk == 2);
    step(RIGHT);                  /* release the vertical keys again */
    assert(game.p.x == 44 && game.p.y == 78 && game.facing == EAST && game.walk == 3);
    /* A direction newly pressed this step wins over the held one; a
       steady diagonal then keeps that facing without flickering. */
    step(RIGHT | DOWN);           /* press DOWN: face south, move east */
    assert(game.facing == SOUTH && game.p.x == 46 && game.p.y == 78);
    step(RIGHT | DOWN);           /* no new key: keep facing, move south */
    assert(game.facing == SOUTH && game.p.x == 46 && game.p.y == 80);
    step(RIGHT);                  /* vertical axis stops: face east again */
    assert(game.facing == EAST && game.p.x == 48 && game.p.y == 80);
    /* Walk back onto the 16-pixel grid that walk_to() starts from
       (the same four north steps play() takes out of the spawn). */
    while ((game.p.x & 15) != 8) step(LEFT);
    for (int i = 0; i < 4; ++i) step(UP);
    assert(game.p.x == 40 && game.p.y == 72);

    /* Sixteen diagonal steps move one axis per step, two pixels at a
       time: eight per axis, the same 32 pixels sixteen cardinal steps
       would cover, ending back on the tile grid. Follow a direction the
       footprint checker proves fully open, using the same alternation
       the movement itself starts with after step(0). */
    static const int dirs[4][2] = {{2, 2}, {2, -2}, {-2, 2}, {-2, -2}};
    step(0);
    int k, px, py;
    for (k = 0; k < 4; ++k) {
        px = game.p.x;
        py = game.p.y;
        bool open = true;
        for (int t = 0; t < 16 && open; ++t) {
            if (!(t & 1)) px += dirs[k][0];
            else py += dirs[k][1];
            if (!can_stand(game.p.room, px, py)) open = false;
        }
        if (open) break;
    }
    assert(k < 4);
    uint8_t dkey = (uint8_t)((dirs[k][0] > 0 ? RIGHT : LEFT) | (dirs[k][1] > 0 ? DOWN : UP));
    int sx = game.p.x, sy = game.p.y;
    for (int t = 0; t < 16; ++t) step(dkey);
    assert(game.p.x == px && game.p.y == py);
    assert(abs(game.p.x - sx) + abs(game.p.y - sy) == 32);
    assert(game.walk == 16);
    assert(game.facing == (dirs[k][0] > 0 ? EAST : WEST));
    assert((game.p.x & 15) == 8 && (game.p.y & 15) == 8);

    /* The west shore: walk_to() positions on the grid, then press into
       the sealed west edge. No motion, no animation, facing the attempt. */
    walk_to(EXIT_E);
    int ey = game.p.y;
    for (int i = 0; i < 200; ++i) step(LEFT);
    assert(game.p.x == 8 && game.p.y == ey);
    for (int i = 0; i < 5; ++i) step(LEFT);
    assert(game.p.x == 8 && game.facing == WEST && !game.walk);
    /* Sliding along the wall: with the horizontal axis blocked the
       vertical one still moves every step, keeping full diagonal speed.
       Eight steps keep the walk_to() grid alignment for what follows. */
    step(0);
    int wy = game.p.y;
    for (int i = 1; i <= 8; ++i) {
        step(LEFT | UP);
        assert(game.p.x == 8 && game.p.y == wy - 2 * i);
        assert(game.facing == WEST && game.walk == (unsigned)i);
    }
    assert((game.p.x & 15) == 8 && (game.p.y & 15) == 8);

    /* Reading a target faces it, and the dialogue it opens ends the
       walk cycle. */
    walk_to(PIP);
    const Stamp *st = rooms[game.p.room].map;
    while (st->kind != PIP) ++st;
    int tx = TILE_X(st) + 8 - game.p.x, ty = TILE_Y(st) + 8 - game.p.y;
    int ax = tx < 0 ? -tx : tx, ay = ty < 0 ? -ty : ty;
    uint8_t want = (ax >= ay && ax) ? (uint8_t)(tx < 0 ? WEST : EAST)
                                    : (uint8_t)(ty < 0 ? NORTH : SOUTH);
    tap(OK);
    assert(game.scene == TALK && game.facing == want && !game.walk);
    while (game.scene == TALK) tap(OK);
    assert(game.scene == FIELD);

    /* Doorways: cross() reports success so travel faces the player into
       the next room; a locked gate fails without moving anything. */
    walk_to(EXIT_E);
    tap(RIGHT);
    assert(game.p.room == LOCKS && game.p.x == 8 && game.facing == EAST);
    walk_to(EXIT_E);
    tap(RIGHT);                    /* east of the locks is shut */
    assert(game.p.room == LOCKS && game.p.x == 248 && game.facing == EAST &&
           !game.walk && game.redraw == STILL);

    /* Continue: facing and the walk cycle are transient, never saved. */
    game.facing = NORTH;
    game.walk = 9;
    Player saved = game.p;
    assert(save_write(&saved));
    game_init();
    step(ENTER);
    /* A present save opens the title on Continue itself. */
    assert(game.scene == TITLE && game.row == 1);
    tap(OK);
    assert(game.scene == FIELD && game.facing == SOUTH && !game.walk);
    puts("ok: facing rules, walk cycle, diagonal pacing, wall slide, doors and load");
}

/* Phase 5: world map navigation, node data, connections, story locks,
   keeper lights and safety. The map is read-only: opening it must not
   move the player or touch progression. */
static void atlas(void) {
    game_init();
    new_game();
    /* Pause -> Map -> atlas -> back, both close keys, same selection. */
    tap(CLEAR);
    assert(game.scene == PAUSED && !game.row);
    tap(DOWN);
    assert(game.row == 1);
    tap(OK);
    assert(game.scene == ATLAS);
    Player before = game.p;
    uint8_t facing = game.facing;
    assert(!memcmp(&before, &game.p, sizeof before));
    tap(BACK);
    assert(game.scene == PAUSED && game.row == 1);
    tap(OK);
    assert(game.scene == ATLAS);
    tap(CLEAR);
    assert(game.scene == PAUSED && game.row == 1);
    tap(UP);
    tap(OK);
    assert(game.scene == FIELD);
    assert(!memcmp(&before, &game.p, sizeof before));
    assert(game.facing == facing && !game.walk);

    /* Eight unique nodes, each inside the pause panel with its label
       line still above the bottom rule. */
    static uint8_t seen[ROOM_COUNT][2];
    for (uint8_t r = 0; r < ROOM_COUNT; ++r) {
        uint8_t x, y;
        assert(atlas_node(r, &x, &y));
        /* Box trim stays inside the panel; the label line stays above
           the bottom rule (x <= 280 would be vacuous for uint8_t). */
        assert(x >= 49 && x <= 240 && y >= 58);
        assert(y + 15 < 198);
        for (uint8_t q = 0; q < r; ++q)
            assert(seen[q][0] != x || seen[q][1] != y);
        seen[r][0] = x;
        seen[r][1] = y;
    }
    uint8_t jx, jy;
    assert(!atlas_node(ROOM_COUNT, &jx, &jy));
    assert(!atlas_node(UINT8_MAX, &jx, &jy));

    /* Exactly the seven real passages (six since Phase 5 plus Crown's
       east landing to Glass Shoal), each drawn once, none sealed, all
       reciprocal in the current world, never a fake connection. */
    unsigned links = 0;
    for (uint8_t r = 0; r < ROOM_COUNT; ++r) {
        for (uint8_t d = 0; d <= SOUTH; ++d) {
            uint8_t peer;
            bool shut;
            if (!atlas_link(&game.p, r, d, &peer, &shut)) {
                /* Either sealed, or the reciprocal twin owns the line. */
                if (rooms[r].exit[d] != SEALED) {
                    uint8_t other = rooms[r].exit[d];
                    assert(other < ROOM_COUNT && other < r &&
                           rooms[other].exit[d ^ 1] == r);
                }
                continue;
            }
            ++links;
            assert(peer < ROOM_COUNT && rooms[r].exit[d] == peer);
            assert(rooms[peer].exit[d ^ 1] == r);
            assert(shut == (world_exit_locked(r, d, &game.p) ||
                            world_exit_locked(peer, d ^ 1, &game.p)));
        }
    }
    assert(links == 7);

    /* Locked passages follow the real gates, answerable from any room. */
    Player p = {0};
    assert(world_exit_locked(LOCKS, EAST, &p));
    assert(world_exit_locked(QUAY, NORTH, &p));
    assert(world_exit_locked(STAIR, NORTH, &p));
    /* Phase 12: Crown's east landing to Glass Shoal opens with Vesper. */
    assert(world_exit_locked(CROWN, EAST, &p));
    assert(!world_exit_locked(SHOAL, WEST, &p)); /* inside the shoal */
    assert(!world_exit_locked(BEACH, EAST, &p));
    assert(!world_exit_locked(QUAY, SOUTH, &p));
    assert(!world_exit_locked(QUAY, EAST, &p));
    assert(!world_exit_locked(STAIR, SOUTH, &p));
    p.cleared = BIT(CLACK);
    assert(!world_exit_locked(LOCKS, EAST, &p));
    assert(world_exit_locked(QUAY, NORTH, &p));
    p.cleared |= BIT(BRIAR);
    assert(world_exit_locked(QUAY, NORTH, &p)); /* one branch keeper short */
    p.cleared |= BIT(NIB);
    assert(!world_exit_locked(QUAY, NORTH, &p));
    assert(world_exit_locked(STAIR, NORTH, &p));
    p.cleared |= BIT(GALE);
    assert(!world_exit_locked(STAIR, NORTH, &p));
    /* Vesper (defeated or spared) opens the shoal landing. */
    p.cleared |= BIT(VESPER);
    assert(!world_exit_locked(CROWN, EAST, &p));
    /* The helper and the gameplay entry point never disagree. */
    static const uint8_t gated[][2] = {{LOCKS, EAST}, {QUAY, NORTH},
                                       {STAIR, NORTH}, {CROWN, EAST}};
    static const uint8_t clears[] = {0, BIT(CLACK), BIT(BRIAR), BIT(NIB),
                                     BRANCHES, ALL_KEEPERS};
    for (unsigned c = 0; c < sizeof clears / sizeof clears[0]; ++c) {
        for (unsigned g = 0; g < sizeof gated / sizeof gated[0]; ++g) {
            game.p.room = gated[g][0];
            game.p.cleared = clears[c];
            assert(world_exit_locked(gated[g][0], gated[g][1], &game.p) ==
                   locked(gated[g][1]));
        }
    }
    game.p = before;

    /* A connection's lock state comes from both ends and tracks progress. */
    uint8_t peer;
    bool shut;
    p = before;
    p.cleared = 0;
    assert(atlas_link(&p, LOCKS, EAST, &peer, &shut) && peer == QUAY && shut);
    assert(!atlas_link(&p, QUAY, WEST, &peer, &shut)); /* twin owns the line */
    p.cleared = ALL_KEEPERS;
    assert(atlas_link(&p, LOCKS, EAST, &peer, &shut) && !shut);
    assert(atlas_link(&p, STAIR, NORTH, &peer, &shut) && peer == CROWN && !shut);

    /* Keeper lights: none on keeper-less rooms, open before the fight,
       beaten after, spared visibly distinct. */
    p.cleared = p.spared = 0;
    assert(atlas_keeper(&p, BEACH) == ATLAS_NONE);
    assert(atlas_keeper(&p, QUAY) == ATLAS_NONE);
    for (uint8_t r = 0; r < ROOM_COUNT; ++r)
        if (rooms[r].keeper < KEEPERS) assert(atlas_keeper(&p, r) == ATLAS_OPEN);
    p.cleared = BIT(CLACK);
    assert(atlas_keeper(&p, LOCKS) == ATLAS_BEATEN);
    assert(atlas_keeper(&p, WOOD) == ATLAS_OPEN);
    p.cleared |= BIT(BRIAR);
    p.spared = BIT(BRIAR);
    assert(atlas_keeper(&p, WOOD) == ATLAS_SPARED);
    assert(atlas_keeper(&p, LOCKS) == ATLAS_BEATEN);
    p.cleared = ALL_KEEPERS;
    p.spared = 0;
    for (uint8_t r = 0; r < ROOM_COUNT; ++r)
        assert(atlas_keeper(&p, r) == (rooms[r].keeper < KEEPERS ? ATLAS_BEATEN
                                                                : ATLAS_NONE));
    p.spared = ALL_KEEPERS;
    for (uint8_t r = 0; r < ROOM_COUNT; ++r)
        if (rooms[r].keeper < KEEPERS) assert(atlas_keeper(&p, r) == ATLAS_SPARED);
    assert(atlas_keeper(NULL, LOCKS) == ATLAS_NONE);
    assert(atlas_keeper(&p, ROOM_COUNT) == ATLAS_NONE);

    /* Invalid inputs fail closed. */
    assert(!atlas_link(NULL, BEACH, EAST, &peer, &shut));
    assert(!atlas_link(&p, ROOM_COUNT, WEST, &peer, &shut));
    assert(!atlas_link(&p, BEACH, 4, &peer, &shut));
    screen(UINT8_MAX);
    assert(game.scene == EXIT);

    /* The objective is the live one and opening the map never changes
       it (or the player). */
    new_game();
    const char *goal = objective();
    for (int i = 0; i < 5; ++i) {
        tap(CLEAR);
        assert(game.scene == PAUSED && !game.row);
        tap(DOWN);
        tap(OK);
        assert(game.scene == ATLAS && objective() == goal);
        tap(BACK);
        assert(game.scene == PAUSED && game.row == 1);
        tap(UP);
        tap(OK);
        assert(game.scene == FIELD && objective() == goal);
    }
    assert(!memcmp(&before, &game.p, sizeof before));
    assert(game.p.x == 40 && game.p.y == 80 && game.p.room == BEACH);
    puts("ok: world map navigation, nodes, connections, locks, keepers and safety");
}

/* A few simple, reproducible arrow holds are enough to clear each pattern.
   Use the same routes in combat rather than suppressing damage. */
static uint8_t dodge_key(const Soul *s) {
    unsigned t = s->tick;
    /* Tempest's +1 shot speed shifts which lanes occupy the centre
       when the fan arrives (tick ~31 instead of ~39): the old
       endpoints sit exactly on a fast lane, so hold the gap instead.
       Standard and Gentle keep the original routes untouched. */
    if (TEMPEST_ON) {
        switch (s->pattern) {
        case QUILLS: case DUAL: return t < 8 ? UP : 0; /* y ~20, between lanes */
        default: break;
        }
    }
    switch (s->pattern) {
    case RAINFALL: return LEFT;
    case QUILLS: case DUAL: return UP;
    case ORBIT: return t < 5 ? UP : LEFT;
    case BREAKERS: case CROSSWIND: case STORM:
        if (t < 1) return 0;
        if (t < 3) return RIGHT;
        if (t < 9) return UP;
        if (t >= 45 && t < 57) return DOWN;
        if (t >= 77 && t < 92) return UP;
        if (t >= 108 && t < 119) return DOWN;
        return 0;
    default: abort();
    }
}

static int high_water;
static void dodge(void) {
    Soul *s = &game.battle.soul;
    assert(game.scene == DODGE);
    int hp = game.p.hp, remaining = 180;
    while (game.scene == DODGE) {
        assert(--remaining > 0);
        step(dodge_key(s));
        assert(s->count <= SHOT_LIMIT && s->x >= 4 && s->y >= 4);
        assert(s->x <= ARENA_W - 5 && s->y <= ARENA_H - 5);
        if (s->count > high_water) high_water = s->count;
        for (int i = 0; i < s->count; ++i) {
            const Shot *p = &s->shots[i];
            assert(p->x >= 3 && p->x < ARENA_W - 3 && p->y >= 3 && p->y < ARENA_H - 3);
        }
        if (game.p.hp != hp) {
            fprintf(stderr, "hit in pattern %d tick %d at %d,%d\n", s->pattern, s->tick, s->x, s->y);
            abort();
        }
    }
    step(0);
    assert(!s->count && game.scene == COMMAND);
}

static void patterns(void) {
    int seen = 0;
    new_game();
    for (int i = 0; i < KEEPERS; ++i) {
        battle_start(i);
        for (int j = 0; j <= enemies[i].steps; ++j) {
            game.battle.trust = j;
            for (int k = 0; k < 3; ++k) {
                soul_begin();
                seen |= BIT(game.battle.soul.pattern);
                dodge();
            }
        }
    }
    assert(seen == (1 << PATTERNS) - 1);
    printf("ok: no-hit input routes for all %d patterns; peak %d/%d live shots\n", PATTERNS, high_water, SHOT_LIMIT);
}

static void battle_cases(void) {
    new_game();
    game.settings = INSTANT;
    battle_start(CLACK);
    tap(BACK);
    assert(game.scene == PAUSED && game.resume == COMMAND);
    tap(CLEAR);
    assert(game.scene == COMMAND && !game.row);
    tap(RIGHT); tap(OK); tap(RIGHT); tap(OK); /* wrong ACT */
    assert(!game.battle.trust && game.scene == RESPONSE);
    tap(OK);
    assert(game.scene == DODGE);
    Soul *s = &game.battle.soul;
    s->shots[0] = s->shots[1] = (Shot){s->x, s->y, 0, 0};
    s->count = 2;
    step(0);
    assert(game.p.hp == 17 && s->guard == 30);
    tap(CLEAR);
    int t = s->tick;
    for (int i = 0; i < 45; ++i) step(0);
    assert(game.scene == PAUSED && t == s->tick);
    tap(BACK);
    assert(game.scene == DODGE && s->tick == t + 1 && game.p.hp == 17);
    while (game.scene == DODGE) step(0);
    assert(game.scene == COMMAND && game.p.hp > 0);
    game.p.hp = 1;
    tap(RIGHT); tap(OK); tap(OK); /* use a bun */
    assert(game.scene == RESPONSE && game.p.hp == 10 && game.p.stock[BUN] == 1);
    tap(OK);
    while (game.scene == DODGE) step(0);
    if (game.scene != FALLEN) {
        game.p.hp = 1;
        tap(LEFT); tap(LEFT); tap(OK);
        assert(game.scene == STRIKE);
        for (int i = 0; i < 50; ++i) step(0);
        assert(game.scene == RESPONSE && game.battle.hp == enemies[CLACK].hp);
        tap(OK);
        while (game.scene == DODGE) step(0);
    }
    assert(game.scene == FALLEN);
    tap(OK);
    assert(game.scene == COMMAND && game.p.hp == 20 && game.p.stock[BUN] == 2);
    tap(LEFT); tap(OK); tap(OK); tap(OK); /* premature mercy */
    assert(game.scene == COMMAND && !game.p.cleared);
    tap(OK); tap(RIGHT); tap(OK); tap(OK);
    assert(game.scene == FIELD && !game.p.cleared);
    assert(!use_item(BUN) && game.p.stock[BUN] == 2);
    game.p.hp = 12;
    assert(use_item(TEA) && game.p.hp == 20 && !game.p.stock[TEA]);
    assert(!use_item(TEA) && !use_item(ITEMS));
    puts("ok: ACT mistakes, collisions, pause, guard, miss, death/retry, items and retreat");
}

static void equipment(void) {
    new_game();
    switch_charm();
    assert(game.p.charm == NONE);
    game.p.hp = 7;
    game.p.progress = BIT(GROTTO);
    game.p.letter = DELIVERED;
    tap(CLEAR); tap(DOWN); tap(DOWN); tap(OK); tap(OK);
    assert(game.scene == PACK && game.p.hp == 16 && game.p.stock[BUN] == 1);
    tap(BACK); tap(DOWN); tap(OK);
    assert(game.scene == PAUSED && game.p.charm == SHELL);
    tap(OK); assert(game.p.charm == LENS);
    tap(OK); assert(game.p.charm == NONE);
    tap(OK); tap(BACK);
    game.settings = INSTANT | GENTLE;
    battle_start(CLACK);
    soul_begin();
    Soul *s = &game.battle.soul;
    s->shots[0] = (Shot){s->x, s->y, 0, 0};
    s->count = 1;
    step(0);
    assert(game.p.hp == 15 && s->guard == 45);
    for (int i = 0; i < 44; ++i) step(0);
    assert(game.p.hp == 15 && s->guard == 1);
    step(0);
    assert(game.p.hp == 14 && s->guard == 45);
    game.settings = INSTANT;
    switch_charm();
    battle_start(VESPER);
    tap(LEFT); tap(OK); tap(RIGHT); tap(OK); /* boss has Back, not Retreat */
    assert(game.scene == COMMAND && game.row == 3);
    game.battle.trust = enemies[VESPER].steps;
    tap(RIGHT); tap(OK);
    assert(game.scene == STRIKE);
    while (game.battle.cursor < 72) step(0);
    tap(CLEAR);
    assert(game.scene == PAUSED && game.battle.cursor == 72);
    tap(CLEAR); tap(OK);
    assert(game.scene == RESPONSE && game.battle.damage == 15 && !game.battle.trust);
    puts("ok: pack, charm cycle, gentle guard duration, boss retreat and timed hit");
}

static void settle(uint8_t id, bool spare) {
    /* Correct ACT rows per keeper (the order bits in enemies[]): the
       sixth string serves the optional Phase 12 encounter if a route
       ever spares Morrow (0,1,0 = Trace, Share light, Trace). */
    static const char *const acts[] = {"01", "10", "01", "101", "011", "010"};
    visit(KEEPER);
    assert(game.scene == COMMAND && game.battle.id == id);
    if (spare) {
        tap(RIGHT);
        for (const char *a = acts[id]; *a; ++a) {
            tap(OK);
            assert(game.scene == ACT);
            if (*a == '1') tap(DOWN);
            tap(OK); tap(OK);
            if (a[1]) dodge();
        }
        assert(game.scene == COMMAND && game.row == 3);
        tap(OK); tap(OK); tap(OK);
    } else {
        while (game.scene == COMMAND) {
            int before = game.battle.hp;
            tap(OK);
            assert(game.scene == STRIKE);
            while (game.battle.cursor < 80) step(0);
            tap(OK);
            assert(game.scene == RESPONSE && game.battle.damage > 0 && game.battle.hp < before);
            tap(OK);
            if (game.scene == DODGE) dodge();
        }
    }
    assert(game.scene == FIELD && (game.p.cleared & BIT(id)));
    assert(!!(game.p.spared & BIT(id)) == spare);
    visit(KEEPER);
    assert(game.scene == FIELD); /* cannot farm an encounter */
}

/* The Player state the final choice inherits: captured in play_full
   immediately before the last Tide Bell, so a route can prove the
   ending decision itself writes no Player byte. */
static Player before_final;

static void play_full(uint8_t peaceful, bool post, bool stay, bool memories,
                      bool late, uint8_t ending) {
    title_screen();
    if (game.row) tap(UP);
    tap(OK); tap(OK); tap(OK);
    assert(game.scene == FIELD && !game.p.cleared && game.p.hp == 20);
    for (int i = 0; i < 4; ++i) step(UP);
    if (memories && !late) {
        visit(MEMORY); /* the memory of the Keel */
        assert(game.p.progress & MEMORY_KEEL);
    }
    visit(BOARD); visit(PIP);
    assert(game.talk.choice == LETTER);
    if (!post) tap(RIGHT);
    tap(OK); tap(OK);
    assert(game.p.letter == (post ? CARRIED : UNSENT));
    visit(CACHE); visit(CACHE);
    assert(game.p.stock[BUN] == 4);
    door(EXIT_E, LOCKS); visit(BOARD); visit(CACHE);
    door(EXIT_E, LOCKS); /* shut until Clack is resolved */
    settle(CLACK, peaceful & BIT(CLACK));
    door(EXIT_E, QUAY);
    if (memories && !late) {
        visit(MEMORY); /* the memory of the Lantern */
        assert(game.p.progress & MEMORY_LANTERN);
    }
    visit(BOARD); visit(FEN); visit(SPRING);
    assert(game.p.letter == (post ? DELIVERED : UNSENT));
    assert(game.p.charm == (post ? SHELL : NONE));
    door(EXIT_N, QUAY);
    door(EXIT_S, WOOD); visit(BOARD); visit(KEEPER);
    assert(game.scene == FIELD);
    visit(RAIN); visit(FLOWER); assert(game.p.tune == 0);
    visit(RAIN); visit(BUDDING); visit(FLOWER);
    assert(game.p.tune == 3);
    settle(BRIAR, peaceful & BIT(BRIAR));
    door(EXIT_N, QUAY); door(EXIT_E, GROTTO);
    if (memories && !late) {
        visit(MEMORY); /* the memory of the Dawn */
        assert(game.p.progress & MEMORY_DAWN);
    }
    visit(CACHE); visit(BOARD);
    assert(game.p.charm == LENS);
    settle(NIB, peaceful & BIT(NIB));
    door(EXIT_W, QUAY);
    /* Exact checkpoint via the pause menu, title and Continue. */
    Player checkpoint = game.p;
    tap(CLEAR); tap(UP); tap(UP); tap(OK);
    assert(game.scene == PAUSED && game.notice && !strcmp(game.notice, "Saved"));
    tap(DOWN); tap(OK); tap(DOWN); tap(OK);
    assert(game.scene == TITLE && game.row == 1);
    tap(OK);
    assert(game.scene == FIELD && !memcmp(&checkpoint, &game.p, sizeof checkpoint));
    door(EXIT_N, STAIR); visit(BOARD); visit(CACHE); door(EXIT_N, STAIR);
    settle(GALE, peaceful & BIT(GALE));
    door(EXIT_N, CROWN); visit(BELL);
    assert(game.scene == FIELD);
    settle(VESPER, peaceful & BIT(VESPER));
    assert(max_hp(&game.p) == 30 && game.p.spared == peaceful);
    if (!late)
        assert(((game.p.progress & MEMORY_FLAGS) == MEMORY_FLAGS) == memories);
    if (memories && late) {
        /* A second collection order for the same route: the three
           fragments last and in reverse - Dawn in the Grotto, the
           Lantern in the Quay, the Keel on the Beach - then back up
           to the bell. */
        door(EXIT_S, STAIR);
        door(EXIT_S, QUAY);
        door(EXIT_E, GROTTO);
        visit(MEMORY);
        assert(game.p.progress & MEMORY_DAWN);
        door(EXIT_W, QUAY);
        visit(MEMORY);
        assert(game.p.progress & MEMORY_LANTERN);
        door(EXIT_W, LOCKS);
        door(EXIT_W, BEACH);
        visit(MEMORY);
        assert(game.p.progress & MEMORY_KEEL);
        door(EXIT_E, LOCKS);
        door(EXIT_E, QUAY);
        door(EXIT_N, STAIR);
        door(EXIT_N, CROWN);
        assert((game.p.progress & MEMORY_FLAGS) == MEMORY_FLAGS);
    }
    visit(BELL); tap(BACK);
    assert(game.scene == FIELD);
    visit(BELL);
    /* The walk to the bell is over; the decision itself must not move
       or rewrite a single Player byte. */
    before_final = game.p;
    if (stay) tap(RIGHT);
    tap(OK);
    assert(game.scene == ENDING && game.ending == ending);
    /* The final choice records the ending in the archive before the
       ending screen exists, and the live view keeps its own origin. */
    assert(game.end_origin == END_LIVE && game.end_stored);
    assert(game.archive_mask & BIT(ending));
    tap(OK);
    assert(game.scene == TITLE);
}

/* The original five-argument entry: no late fragments. */
static void play(uint8_t peaceful, bool post, bool stay, bool memories,
                 uint8_t ending) {
    play_full(peaceful, post, stay, memories, false, ending);
}

/* Stand wherever the fragment in `room` is nearest and interact with it
   for real: the flag must appear exactly once and nothing else in the
   Player may move. A second touch repeats the already-found reply and
   never grants anything again. */
static void touch_fragment(uint8_t room) {
    game.p.room = room;
    bool reached = false;
    for (uint8_t y = 8; y <= 152 && !reached; y += 8)
        for (int x = 8; x <= 248 && !reached; x += 8) {
            game.p.x = (uint8_t)x;
            game.p.y = (uint8_t)y;
            if (can_stand(room, x, y) && nearby() == MEMORY) reached = true;
        }
    assert(reached);
    tap(OK);
    assert(game.scene == TALK && game.talk.speaker &&
           !strcmp(game.talk.speaker, "Memory"));
    while (game.scene == TALK) tap(OK);
    assert(game.scene == FIELD);
}

/* One Ring-bell decision with the given echoes and keeper states. Stay
   is checked separately and must always watch. */
static void final_choice(uint8_t memories, uint8_t spared, bool stay) {
    game_init();
    new_game();
    game.p.progress |= memories;
    game.p.spared = spared;
    game.p.cleared = spared; /* spared implies cleared */
    game.scene = TALK;
    game.talk.page = "x";
    game.talk.length = 1;
    game.talk.shown = 1;
    game.talk.choice = FINAL;
    game.talk.speaker = "Tide Bell";
    game.talk.face = CHIME;
    game.row = stay ? 1 : 0;
    tap(OK);
    assert(game.scene == ENDING && game.end_origin == END_LIVE);
    /* Mirror of the production rule: only the five story-keeper bits
       decide (Phase 12), so any Morrow bit in `spared` is ignored. */
    uint8_t story = (uint8_t)(spared & STORY_KEEPERS);
    uint8_t want;
    if (stay) want = WATCH;
    else if (memories == MEMORY_FLAGS && story == STORY_KEEPERS)
        want = REMEMBRANCE;
    else if (story == STORY_KEEPERS) want = CHORUS;
    else if (!story) want = SILENCE;
    else want = ECHO;
    assert(game.ending == want);
    assert(game.end_stored && (game.archive_mask & BIT(want)));
}

/* Phase 8: the three memory fragments and the fifth ending. Every
   collection order, once-only grants, read-only side effects, the full
   final-choice decision table and the archived retry for the new
   ending. */
static void echoes_test(void) {
    Input quiet = {0};
    static const uint8_t mbits[3] = {MEMORY_KEEL, MEMORY_LANTERN, MEMORY_DAWN};

    /* All six collection orders: each fragment grants exactly one new
       flag, never twice, and no other Player byte moves. */
    static const uint8_t orders[6][3] = {
        {BEACH, QUAY, GROTTO}, {BEACH, GROTTO, QUAY},
        {QUAY, BEACH, GROTTO}, {QUAY, GROTTO, BEACH},
        {GROTTO, BEACH, QUAY}, {GROTTO, QUAY, BEACH}
    };
    for (uint8_t o = 0; o < 6; ++o) {
        game_init();
        new_game();
        Player base = game.p;
        for (uint8_t i = 0; i < 3; ++i) {
            uint8_t room = orders[o][i];
            uint8_t bit = room_memory_bit(room);
            assert(bit == mbits[room == BEACH ? 0 : room == QUAY ? 1 : 2]);
            touch_fragment(room);
            assert(game.p.progress & bit);
            assert(journal_memory_count(&game.p) == i + 1);
            /* Nothing but the progress byte and the standing position
               may differ from the fresh player: no hp, stock, keepers,
               letter, tune or charm is touched by a fragment. */
            assert(game.p.hp == base.hp &&
                   !memcmp(game.p.stock, base.stock, sizeof base.stock) &&
                   game.p.cleared == base.cleared && game.p.spared == base.spared &&
                   game.p.letter == base.letter && game.p.tune == base.tune &&
                   game.p.charm == base.charm);
            /* Re-interacting grants nothing twice. */
            uint8_t held = game.p.progress;
            touch_fragment(room);
            assert(game.p.progress == held);
            assert(journal_memory_count(&game.p) == i + 1);
        }
        /* Caches stay independent from the echoes. */
        assert(journal_cache_count(&game.p) == 0);
        assert((game.p.progress & CACHE_ROOMS) == 0);
        /* The journal helpers agree with the live bytes. */
        assert(journal_memory_count(&game.p) == 3);
        /* An injected fragment in a room that has none changes nothing. */
        game.p.room = CROWN;
        Player before = game.p;
        game.scene = TALK;
        game.talk.page = "x";
        game.talk.length = 1;
        game.talk.shown = 1;
        game.talk.choice = PLAIN;
        game.talk.speaker = "Memory";
        game.talk.face = CHIME;
        interact(MEMORY);
        assert(game.scene == TALK);
        assert(!memcmp(&before, &game.p, sizeof before));
        while (game.scene == TALK) tap(OK);
        assert(game.scene == FIELD);
    }

    /* The complete decision table: eight memory combinations against
       three keeper states, both final choices. The original four
       endings stay reachable, and Stay always watches. */
    for (uint8_t m = 0; m < 8; ++m) {
        uint8_t mem = 0;
        for (uint8_t i = 0; i < 3; ++i)
            if (m & (1u << i)) mem |= mbits[i];
        static const uint8_t spares[3] = {0, BIT(NIB), ALL_KEEPERS};
        for (uint8_t i = 0; i < 3; ++i) {
            final_choice(mem, spares[i], false);
            final_choice(mem, spares[i], true);
        }
    }
    /* A fully peaceful run without all three echoes is still CHORUS. */
    final_choice(0, ALL_KEEPERS, false);
    final_choice(MEMORY_KEEL | MEMORY_LANTERN, ALL_KEEPERS, false);
    /* All three echoes plus every keeper spared is REMEMBRANCE. */
    final_choice(MEMORY_FLAGS, ALL_KEEPERS, false);

    /* The DEL retry path works for the fifth ending: a failed write
       leaves end_stored clear, and DEL records it in place. */
    game_init();
    new_game();
    game.ending = REMEMBRANCE;
    game.end_origin = END_LIVE;
    game.end_stored = 0;
    game.scene = ENDING;
    game.row = 0;
    game.redraw = FULL;
    tap(BACK);
    assert(game.scene == ENDING && game.end_stored);
    assert(game.archive_mask & BIT(REMEMBRANCE));

    game_init();
    (void)quiet;
    puts("ok: three echoes in six orders, once-only grants, full final-choice table, retry");
}

/* Phase 9: the three-state Tide selector. Standard, Gentle and
   Tempest cycle forward (2nd/ENTER/RIGHT) and backward (LEFT) with
   deterministic simultaneous-key resolution, the Text setting stays
   independent, the mode survives a New Game, and Options touches
   nothing but the settings byte. */
static void tide_options(void) {
    game_init();
    assert(!game.settings); /* game_init restores Standard. */
    step(ENTER);
    /* A checkpoint from an earlier route opens the title on Continue. */
    if (game.row) tap(UP);
    assert(game.scene == TITLE && !game.row);
    tap(DOWN); tap(DOWN); tap(OK);
    assert(game.scene == OPTIONS && !game.row);
    Player player = game.p;
    uint8_t archive = game.archive_mask;

    /* The Text row keeps its exact controls and never disturbs Tide. */
    tap(OK);
    assert(game.settings == INSTANT);
    tap(RIGHT);
    assert(!game.settings);
    tap(LEFT);
    assert(game.settings == INSTANT);

    /* Forward from Standard: Gentle, Tempest, wrap to Standard. */
    tap(DOWN);
    assert(game.row == 1);
    tap(ENTER);
    assert(game.settings == (INSTANT | GENTLE));
    tap(SECOND);
    assert(game.settings == (INSTANT | TEMPEST));
    tap(RIGHT);
    assert(game.settings == INSTANT);

    /* Backward from Standard: Tempest, Gentle, wrap to Standard. */
    tap(LEFT);
    assert(game.settings == (INSTANT | TEMPEST));
    tap(LEFT);
    assert(game.settings == (INSTANT | GENTLE));
    tap(LEFT);
    assert(game.settings == INSTANT);

    /* One press event is at most one transition: a forward key wins
       over a simultaneous LEFT, so opposing keys never double-step. */
    tap(LEFT | RIGHT);
    assert(game.settings == (INSTANT | GENTLE));
    tap(OK | LEFT);
    assert(game.settings == (INSTANT | TEMPEST));
    tap(SECOND | ENTER | LEFT);
    assert(game.settings == INSTANT);
    /* An arrow sharing the edge moves no cursor and still steps once. */
    tap(LEFT | UP);
    assert(game.settings == (INSTANT | TEMPEST) && game.row == 1);
    tap(RIGHT | DOWN);
    assert(game.settings == INSTANT && game.row == 1);
    /* GENTLE and TEMPEST are never set together. */
    assert(!((game.settings & GENTLE) && (game.settings & TEMPEST)));

    /* Moving to the Text row and back preserves the selected mode. */
    tap(LEFT | RIGHT); /* Standard -> Gentle */
    tap(LEFT | RIGHT); /* Gentle -> Tempest */
    tap(UP);
    assert(game.row == 0 && game.settings == (INSTANT | TEMPEST));
    tap(DOWN);
    assert(game.row == 1 && game.settings == (INSTANT | TEMPEST));
    tap(RIGHT); /* forward wrap: Tempest -> Standard again */

    /* Options never mutates Player or the archive. */
    assert(!memcmp(&player, &game.p, sizeof player) && game.archive_mask == archive);
    assert(!(game.settings & GENTLE) && !(game.settings & TEMPEST));

    /* Back returns to the title with the existing cursor behaviour. */
    tap(BACK);
    assert(game.scene == TITLE && game.row == 2);

    /* A New Game keeps the chosen mode for the rest of the session. */
    tap(OK); /* Options again from the title's row 2 */
    tap(DOWN); tap(RIGHT); tap(RIGHT); /* Standard -> Gentle -> Tempest */
    assert(game.settings == (INSTANT | TEMPEST));
    tap(BACK);
    assert(game.scene == TITLE && game.row == 2);
    tap(UP); tap(UP);
    assert(!game.row);
    tap(OK);
    assert(game.scene == TALK && game.p.hp == 20 && game.p.room == BEACH);
    assert(game.settings == (INSTANT | TEMPEST)); /* Text bit rides along */
    tap(CLEAR);
    assert(game.scene == PAUSED);
    game_init();
    assert(!game.settings); /* and a fresh boot is Standard again. */
    puts("ok: three-state Tide selector, simultaneous keys, Text independence, New Game keeps mode");
}

/* Phase 9 combat profile: Standard keeps the Phase 8 numbers exactly,
   Gentle keeps -1 power and the 45-tick guard, Tempest adds +1 power
   after charm mitigation with a 20-tick guard, and Shell still nets
   -1 in every mode. */
static void tempest_rules(void) {
    static const uint8_t modes[3] = {0, GENTLE, TEMPEST};
    static const uint8_t guards[3] = {30, 45, 20};
    new_game();
    for (uint8_t m = 0; m < 3; ++m) {
        game.settings = modes[m];
        /* Power with and without Shell. */
        for (uint8_t shell = 0; shell < 2; ++shell) {
            game.p.charm = shell ? SHELL : NONE;
            battle_start(CLACK);
            soul_begin();
            int want = enemies[CLACK].power + (modes[m] == TEMPEST) -
                       (modes[m] == GENTLE) - shell;
            assert(game.battle.soul.power == want);
            assert(GUARD_TICKS == guards[m]);
            assert(!game.battle.soul.guard);
        }
        game.p.charm = NONE;

        /* One parked shot counts the exact damage and guard window. */
        battle_start(CLACK);
        soul_begin();
        Soul *s = &game.battle.soul;
        s->shots[0] = s->shots[1] = (Shot){s->x, s->y, 0, 0};
        s->count = 2;
        int hp = game.p.hp, power = s->power, guard = GUARD_TICKS;
        s->tick = 0; /* park the attack clock: no volley interferes */
        step(0);
        assert(game.p.hp == hp - power && s->guard == guard);
        for (int i = 1; i < guard; ++i) {
            s->tick = 0;
            step(0);
            assert(s->guard == guard - i);
        }
        s->tick = 0;
        step(0); /* guard expired inside this step: the shot re-hits */
        assert(s->guard == guard && game.p.hp == hp - 2 * power);
    }

    /* battle_ready ignores the mode and still fails closed. */
    game.settings = TEMPEST;
    new_game();
    battle_start(CLACK);
    soul_begin();
    assert(game.scene == DODGE && battle_ready(DODGE) && battle_ready(COMMAND));
    game.battle.turn = ATTACK_CYCLE;
    assert(!battle_ready(DODGE) && !battle_ready(COMMAND));
    game.battle.turn = 0;
    game.battle.soul.pattern = PATTERNS;
    assert(!battle_ready(DODGE));
    game.battle.soul.pattern = BREAKERS;
    assert(battle_ready(DODGE));
    game.settings = 0;
    assert(battle_ready(DODGE));
    game_init();
    puts("ok: standard/gentle/tempest power, Shell in all modes, 30/45/20 guard, battle_ready");
}

/* First volley of one (keeper, turn) pattern under given settings;
   every pattern spawns on tick 12, well before any collision. */
static uint8_t first_volley(uint8_t settings, uint8_t id, uint8_t turn, Shot *out) {
    new_game();
    game.settings = settings;
    battle_start(id);
    game.battle.turn = turn;
    soul_begin();
    Soul *s = &game.battle.soul;
    for (uint8_t waited = 0; !s->count; ++waited) {
        assert(waited < 40);
        step(0);
    }
    assert(game.p.hp == 20); /* nothing can reach the soul this early */
    memcpy(out, s->shots, s->count * sizeof *out);
    return s->count;
}

/* Phase 9: all seven patterns in all three modes. Gentle's velocities
   are byte-identical to Standard; Tempest pushes every non-zero
   component one unit further in its own direction, zeros stay zero,
   spawn coordinates never move and nothing wraps. */
static void patterns_by_mode(void) {
    int seen = 0;
    Shot base[SHOT_LIMIT], gent[SHOT_LIMIT], temp[SHOT_LIMIT];
    for (uint8_t id = 0; id < KEEPERS; ++id) {
        for (uint8_t turn = 0; turn < ATTACK_CYCLE; ++turn) {
            uint8_t nb = first_volley(0, id, turn, base);
            uint8_t ng = first_volley(GENTLE, id, turn, gent);
            uint8_t nt = first_volley(TEMPEST, id, turn, temp);
            assert(nb == ng && nb == nt && nb && nb <= SHOT_LIMIT);
            seen |= BIT(game.battle.soul.pattern);
            for (uint8_t i = 0; i < nb; ++i) {
                assert(gent[i].x == base[i].x && gent[i].y == base[i].y &&
                       gent[i].dx == base[i].dx && gent[i].dy == base[i].dy);
                /* The capture runs after the spawn step's single move,
                   so compare the implied spawn coordinates instead. */
                assert((int)temp[i].x - temp[i].dx == (int)base[i].x - base[i].dx &&
                       (int)temp[i].y - temp[i].dy == (int)base[i].y - base[i].dy);
                static const int8_t want[2] = {-1, 1}; /* index: negative, positive */
                int8_t wd = base[i].dx, we = base[i].dy;
                if (wd) wd = (int8_t)(wd + want[wd > 0]);
                if (we) we = (int8_t)(we + want[we > 0]);
                assert(temp[i].dx == wd && temp[i].dy == we);
                assert(temp[i].dx >= -4 && temp[i].dx <= 4 &&
                       temp[i].dy >= -4 && temp[i].dy <= 4);
            }
        }
    }
    assert(seen == (1 << PATTERNS) - 1);

    /* Full attacks under Tempest: the same no-hit routes hold, counts
       stay inside SHOT_LIMIT and every live shot stays in bounds. */
    for (uint8_t m = 0; m < 3; ++m) {
        static const uint8_t modes[3] = {0, GENTLE, TEMPEST};
        int mode_seen = 0;
        new_game();
        game.settings = modes[m];
        for (int i = 0; i < KEEPERS; ++i) {
            battle_start(i);
            for (int j = 0; j <= enemies[i].steps; ++j) {
                game.battle.trust = j;
                for (int k = 0; k < 3; ++k) {
                    soul_begin();
                    mode_seen |= BIT(game.battle.soul.pattern);
                    dodge();
                }
            }
        }
        assert(mode_seen == (1 << PATTERNS) - 1);
    }
    game_init();
    puts("ok: seven patterns x three modes - velocities, no-hit routes, bounds and shot limits");
}

/* Phase 9: the difficulty never changes where a route ends. Every
   ending stays obtainable under every mode with the same scripted
   inputs — including Daybreak, whose five preconditions the full
   peaceful route meets identically in all three modes — and no route
   writes the mode back into settings. */
static void difficulty_routes(void) {
    static const uint8_t modes[3] = {0, GENTLE, TEMPEST};
    for (uint8_t m = 0; m < 3; ++m) {
        game_init();
        /* INSTANT text (as the original route group runs) stays constant
           so only the Tide mode varies between the three runs. */
        game.settings = (uint8_t)(modes[m] | INSTANT);
        play(STORY_KEEPERS, true, false, false, CHORUS);
        play(0, false, false, false, SILENCE);
        play(BIT(NIB), false, false, false, ECHO);
        play(BIT(GALE) | BIT(CLACK), true, true, false, WATCH);
        play(STORY_KEEPERS, true, false, true, DAYBREAK);
        /* The fifth ending still routes when exactly one Daybreak
           precondition is missing: the letter stays unsent. */
        play(STORY_KEEPERS, false, false, true, REMEMBRANCE);
        assert(game.settings == (uint8_t)(modes[m] | INSTANT));
        /* The route resolves the five story keepers only; the optional
           Morrow bit is never set by it (Phase 12). */
        assert(game.p.cleared == STORY_KEEPERS && game.p.spared == STORY_KEEPERS);
    }
    game_init();
    puts("ok: six endings on full routes in standard, gentle and tempest");
}


/* Phase 10: Tideglass, the fourth charm. charm_unlocked is the single
   unlock rule the pause menu, the cycle and the save validator share. */
static void charm_unlocks(void) {
    Player p = {0};
    static const uint8_t mbits[3] = {MEMORY_KEEL, MEMORY_LANTERN, MEMORY_DAWN};

    assert(!charm_unlocked(NULL, NONE) && !charm_unlocked(NULL, TIDEGLASS));
    /* Safe for every byte value of the charm id. */
    for (unsigned c = 0; c <= 255; ++c)
        assert(charm_unlocked(&p, (uint8_t)c) == (c == NONE));

    assert(charm_unlocked(&p, NONE));
    assert(!charm_unlocked(&p, SHELL) && !charm_unlocked(&p, LENS) &&
           !charm_unlocked(&p, TIDEGLASS));

    p.letter = DELIVERED;
    assert(charm_unlocked(&p, SHELL));
    assert(!charm_unlocked(&p, TIDEGLASS)); /* Echoes still missing */

    p.letter = UNSENT;
    p.progress = BIT(GROTTO);
    assert(charm_unlocked(&p, LENS));
    assert(!charm_unlocked(&p, TIDEGLASS));

    /* All eight Echo combinations: Tideglass needs exactly the three
       Echo bits, whatever the caches and keepers look like. */
    for (uint8_t m = 0; m < 8; ++m) {
        p.progress = BIT(GROTTO);
        for (uint8_t i = 0; i < 3; ++i)
            if (m & (1u << i)) p.progress |= mbits[i];
        p.cleared = ALL_KEEPERS;
        p.spared = (m == 7) ? ALL_KEEPERS : 0;
        assert(charm_unlocked(&p, TIDEGLASS) == (m == 7));
    }
    /* Echoes alone unlock it: no keeper spared, none cleared. */
    p.cleared = p.spared = 0;
    p.progress = MEMORY_FLAGS;
    assert(charm_unlocked(&p, TIDEGLASS));
    /* Spared keepers without Echoes never unlock it. */
    p.progress = 0;
    p.spared = ALL_KEEPERS;
    assert(!charm_unlocked(&p, TIDEGLASS));
    game_init();
    puts("ok: charm_unlocked NULL, bounds, Shell, Lens, eight Echo combos, no spare dependence");
}

/* The pause-menu cycle: every unlock combination, one step per event,
   corrupt values recovering, and no Player byte but charm moving. */
static void charm_cycle(void) {
    Player before;

    new_game();
    switch_charm(); /* nothing unlocked */
    assert(game.p.charm == NONE);

    game.p.letter = DELIVERED; /* Shell only */
    switch_charm();
    assert(game.p.charm == SHELL);
    switch_charm();
    assert(game.p.charm == NONE);

    new_game(); /* Lens only: Shell unavailable */
    game.p.progress = BIT(GROTTO);
    switch_charm();
    assert(game.p.charm == LENS);
    switch_charm();
    assert(game.p.charm == NONE);

    new_game(); /* Tideglass only: Shell and Lens unavailable */
    game.p.progress = MEMORY_FLAGS;
    switch_charm();
    assert(game.p.charm == TIDEGLASS);
    switch_charm();
    assert(game.p.charm == NONE);

    new_game(); /* Shell + Lens, Tideglass locked: the old order */
    game.p.letter = DELIVERED;
    game.p.progress = BIT(GROTTO);
    switch_charm();
    assert(game.p.charm == SHELL);
    switch_charm();
    assert(game.p.charm == LENS);
    switch_charm();
    assert(game.p.charm == NONE);

    new_game(); /* Shell + Tideglass, Lens locked: skips LENS */
    game.p.letter = DELIVERED;
    game.p.progress = MEMORY_FLAGS;
    switch_charm();
    assert(game.p.charm == SHELL);
    switch_charm();
    assert(game.p.charm == TIDEGLASS);
    switch_charm();
    assert(game.p.charm == NONE);

    new_game(); /* Lens + Tideglass, Shell locked: skips SHELL */
    game.p.progress = BIT(GROTTO) | MEMORY_FLAGS;
    switch_charm();
    assert(game.p.charm == LENS);
    switch_charm();
    assert(game.p.charm == TIDEGLASS);
    switch_charm();
    assert(game.p.charm == NONE);

    /* All four unlocked: one event performs exactly one transition. */
    new_game();
    game.p.letter = DELIVERED;
    game.p.progress = BIT(GROTTO) | MEMORY_FLAGS;
    before = game.p;
    switch_charm();
    assert(game.p.charm == SHELL);
    switch_charm();
    assert(game.p.charm == LENS);
    switch_charm();
    assert(game.p.charm == TIDEGLASS);
    switch_charm();
    assert(game.p.charm == NONE);
    for (uint8_t i = 0; i < 8; ++i) switch_charm();
    game.p.charm = before.charm;
    assert(!memcmp(&before, &game.p, sizeof before)); /* progress untouched */

    /* A corrupt current value recovers to the first unlocked charm. */
    new_game();
    game.p.charm = CHARM_COUNT;
    switch_charm();
    assert(game.p.charm == NONE);
    game.p.charm = UINT8_MAX;
    game.p.letter = DELIVERED;
    switch_charm();
    assert(game.p.charm == SHELL);

    game_init();
    puts("ok: four-charm cycle, skipped unlocks, one step per event, corrupt recovery, Player bytes");
}

/* One deterministic FIGHT resolution: the equipment group's proven
   timed-hit route, repeated with each charm equipped. */
static uint8_t strike_damage(uint8_t charm) {
    new_game();
    game.settings = INSTANT;
    game.p.charm = charm;
    battle_start(VESPER);
    tap(LEFT); tap(OK); tap(RIGHT); tap(OK);
    assert(game.scene == COMMAND && game.row == 3);
    game.battle.trust = enemies[VESPER].steps;
    tap(RIGHT); tap(OK);
    assert(game.scene == STRIKE);
    while (game.battle.cursor < 72) step(0);
    tap(CLEAR);
    assert(game.scene == PAUSED && game.battle.cursor == 72);
    tap(CLEAR); tap(OK);
    assert(game.scene == RESPONSE && !game.battle.trust);
    return game.battle.damage;
}

/* Charm combat: the exact FIGHT bonuses and the real soul_begin()
   incoming power for every charm, with no second copy of the formula. */
static void charm_combat(void) {
    static const uint8_t order[4] = {NONE, SHELL, LENS, TIDEGLASS};
    int base, shell, lens, glass;

    /* FIGHT: Shell adds nothing, Lens two, Tideglass one, never both. */
    base = strike_damage(NONE);
    shell = strike_damage(SHELL);
    lens = strike_damage(LENS);
    glass = strike_damage(TIDEGLASS);
    assert(base == 13); /* the perfect-strike value at cursor 72 */
    assert(shell == base && lens == base + 2 && glass == base + 1);
    assert(lens - glass == 1);

    /* Incoming power through the real combat calculation, Standard,
       enemy base 3: NONE 3, SHELL 2, LENS 3, TIDEGLASS 2. */
    static const int incoming[4] = {3, 2, 3, 2};
    for (uint8_t c = 0; c < 4; ++c) {
        new_game();
        game.settings = 0;
        game.p.charm = order[c];
        battle_start(CLACK);
        soul_begin();
        assert(game.battle.soul.power == incoming[c]);
        assert(game.battle.soul.power >= 1); /* no underflow */
    }
    assert(incoming[LENS] == incoming[NONE]); /* Lens never defends */
    assert(incoming[TIDEGLASS] == incoming[SHELL]); /* same defensive term */

    game_init();
    puts("ok: FIGHT +0/+2/+1, incoming Shell and Tideglass -1, Lens unchanged, no stacking");
}

/* First volley of one (keeper, turn) pattern with a chosen charm;
   like first_volley, but the charm survives the fresh-game reset. */
static uint8_t charm_volley(uint8_t charm, uint8_t id, uint8_t turn, Shot *out) {
    new_game();
    game.p.charm = charm;
    battle_start(id);
    game.battle.turn = turn;
    soul_begin();
    Soul *s = &game.battle.soul;
    for (uint8_t waited = 0; !s->count; ++waited) {
        assert(waited < 40);
        step(0);
    }
    assert(game.p.hp == 20); /* nothing can reach the soul this early */
    memcpy(out, s->shots, s->count * sizeof *out);
    return s->count;
}

/* All four charms in all three difficulties: the exact power table,
   unchanged30/45/20 guards, no underflow on any enemy, and Tideglass
   never touching a projectile. */
static void charm_difficulty(void) {
    static const uint8_t modes[3] = {0, GENTLE, TEMPEST};
    static const uint8_t guards[3] = {30, 45, 20};
    static const uint8_t order[4] = {NONE, SHELL, LENS, TIDEGLASS};
    static const int table[3][4] = {
        {3, 2, 3, 2},  /* Standard */
        {2, 1, 2, 1},  /* Gentle   */
        {4, 3, 4, 3}   /* Tempest  */
    };

    new_game();
    for (uint8_t m = 0; m < 3; ++m) {
        game.settings = modes[m];
        for (uint8_t c = 0; c < 4; ++c) {
            game.p.charm = order[c];
            battle_start(CLACK);
            soul_begin();
            assert(game.battle.soul.power == table[m][c]);
            assert(GUARD_TICKS == guards[m]);
            assert(!game.battle.soul.guard);
        }
    }

    /* No enemy power underflows or overflows in any of the twelve
       charm-and-difficulty combinations. */
    for (uint8_t id = 0; id < KEEPERS; ++id)
        for (uint8_t m = 0; m < 3; ++m)
            for (uint8_t c = 0; c < 4; ++c) {
                game.settings = modes[m];
                game.p.charm = order[c];
                battle_start(id);
                soul_begin();
                int p = game.battle.soul.power;
                assert(p >= 1 && p <= 127);
            }

    /* Tideglass changes no projectile: every (keeper, turn) first
       volley matches the uncharmed one, in Standard and in Tempest. */
    game.settings = 0;
    Shot none[SHOT_LIMIT], glass[SHOT_LIMIT];
    for (uint8_t id = 0; id < KEEPERS; ++id)
        for (uint8_t turn = 0; turn < ATTACK_CYCLE; ++turn) {
            uint8_t a = charm_volley(NONE, id, turn, none);
            uint8_t b = charm_volley(TIDEGLASS, id, turn, glass);
            assert(a == b && !memcmp(none, glass, a * sizeof(Shot)));
        }
    game.settings = TEMPEST;
    {
        uint8_t a = charm_volley(NONE, CLACK, 0, none);
        uint8_t b = charm_volley(TIDEGLASS, CLACK, 0, glass);
        assert(a == b && !memcmp(none, glass, a * sizeof(Shot)));
    }

    game_init();
    puts("ok: charm x difficulty power table, guards 30/45/20, all enemies in range, velocities untouched");
}

/* Phase 11: the real TALK ring against the current game state; the
   helper and the interaction must never disagree. */
static uint8_t ring_state(bool stay) {
    game.scene = TALK;
    game.talk.page = "x";
    game.talk.length = 1;
    game.talk.shown = 1;
    game.talk.choice = FINAL;
    game.talk.speaker = "Tide Bell";
    game.talk.face = CHIME;
    game.row = stay ? 1 : 0;
    tap(OK);
    assert(game.scene == ENDING && game.end_origin == END_LIVE);
    assert(game.end_stored && (game.archive_mask & BIT(game.ending)));
    if (!stay) {
        /* Phase 14: Tidelight only ever appears when its helper says
           so, and every other state must still agree exactly with
           daybreak_ready - so the seventh ending can neither hide a
           Daybreak nor appear without its seven conditions. */
        if (game.ending == TIDELIGHT) assert(tidelight_ready(&game.p));
        else assert(daybreak_ready(&game.p) == (game.ending == DAYBREAK));
    }
    return game.ending;
}

/* Assemble one final-choice state and ring it for real. */
static uint8_t ring(uint8_t memories, uint8_t spared, uint8_t letter,
                    uint8_t caches, uint8_t tune, bool stay) {
    game_init();
    new_game();
    game.p.progress |= (uint8_t)(memories | caches);
    game.p.spared = spared;
    game.p.cleared = spared; /* spared implies cleared */
    game.p.letter = letter;
    game.p.tune = tune;
    return ring_state(stay);
}

/* The five preconditions filled in, on the current game state. */
static void fill_full(void) {
    game.p.progress |= (uint8_t)(MEMORY_FLAGS | CACHE_ROOMS);
    game.p.spared = ALL_KEEPERS;
    game.p.cleared = ALL_KEEPERS;
    game.p.letter = DELIVERED;
    game.p.tune = 3;
}

/* Phase 11: the sixth ending's decision matrix. Stay always wins;
   Daybreak needs all five preconditions; with exactly one missing the
   fifth ending (or one of the original four) still decides, so
   REMEMBRANCE stays independently reachable. */
static void daybreak_rules(void) {
    static const uint8_t modes[3] = {0, GENTLE, TEMPEST};
    Player p, before;

    /* The complete set rings Daybreak; Stay still watches. */
    assert(ring(MEMORY_FLAGS, ALL_KEEPERS, DELIVERED, CACHE_ROOMS, 3, false) == DAYBREAK);
    assert(ring(MEMORY_FLAGS, ALL_KEEPERS, DELIVERED, CACHE_ROOMS, 3, true) == WATCH);

    /* Any single missing precondition falls back to Remembrance. */
    assert(ring(MEMORY_FLAGS, ALL_KEEPERS, DELIVERED, 0, 3, false) == REMEMBRANCE);
    assert(ring(MEMORY_FLAGS, ALL_KEEPERS, CARRIED, CACHE_ROOMS, 3, false) == REMEMBRANCE);
    assert(ring(MEMORY_FLAGS, ALL_KEEPERS, DELIVERED, CACHE_ROOMS, 2, false) == REMEMBRANCE);
    assert(ring(MEMORY_FLAGS, ALL_KEEPERS, DELIVERED, CACHE_ROOMS, 0, false) == REMEMBRANCE);

    /* Missing an Echo means no Daybreak; with every Echo but not every
       spare the original four decide. */
    assert(ring(MEMORY_KEEL, ALL_KEEPERS, DELIVERED, CACHE_ROOMS, 3, false) == CHORUS);
    assert(ring(MEMORY_FLAGS, BIT(NIB), DELIVERED, CACHE_ROOMS, 3, false) == ECHO);
    assert(ring(MEMORY_FLAGS, 0, DELIVERED, CACHE_ROOMS, 3, false) == SILENCE);
    assert(ring(0, ALL_KEEPERS, DELIVERED, CACHE_ROOMS, 3, false) == CHORUS);
    assert(ring(0, BIT(NIB), DELIVERED, CACHE_ROOMS, 3, false) == ECHO);

    /* Every charm gives the same answer... */
    for (uint8_t c = 0; c < CHARM_COUNT; ++c) {
        game_init();
        new_game();
        fill_full();
        game.p.charm = c;
        assert(ring_state(false) == DAYBREAK);
    }
    /* ...and so does every difficulty, which the ring never reads. */
    for (uint8_t m = 0; m < 3; ++m) {
        game_init();
        new_game();
        game.settings = (uint8_t)(modes[m] | INSTANT);
        fill_full();
        assert(ring_state(false) == DAYBREAK);
        assert(game.settings == (uint8_t)(modes[m] | INSTANT));
    }

    /* The pure helper: NULL fails, it never mutates the Player it
       reads, and every prerequisite fails on its own. */
    memset(&p, 0, sizeof p);
    p.spared = ALL_KEEPERS;
    p.progress = (uint8_t)(MEMORY_FLAGS | CACHE_ROOMS);
    p.letter = DELIVERED;
    p.tune = 3;
    assert(daybreak_ready(&p));
    assert(!daybreak_ready(NULL));
    before = p;
    assert(daybreak_ready(&p));
    assert(!memcmp(&before, &p, sizeof p));

    p.spared = BIT(NIB);
    assert(!daybreak_ready(&p));
    p.spared = ALL_KEEPERS;
    p.progress &= (uint8_t)~MEMORY_KEEL;
    assert(!daybreak_ready(&p));
    p.progress |= MEMORY_KEEL;
    p.progress &= (uint8_t)~MEMORY_LANTERN;
    assert(!daybreak_ready(&p));
    p.progress |= MEMORY_LANTERN;
    p.progress &= (uint8_t)~MEMORY_DAWN;
    assert(!daybreak_ready(&p));
    p.progress |= MEMORY_DAWN;
    p.progress &= (uint8_t)~BIT(GROTTO); /* one cache */
    assert(!daybreak_ready(&p));
    p.progress |= BIT(GROTTO);
    p.progress &= (uint8_t)~BIT(STAIR);  /* another cache */
    assert(!daybreak_ready(&p));
    p.progress |= BIT(STAIR);
    p.letter = CARRIED;
    assert(!daybreak_ready(&p));
    p.letter = DELIVERED;
    p.tune = 2;
    assert(!daybreak_ready(&p));
    p.tune = 3;

    /* Out-of-range values fail closed, extra keeper bits are ignored
       (the helper masks to the five story keepers), and the same facts
       in a different build order give the same answer. */
    p.tune = 4;
    assert(!daybreak_ready(&p));
    p.tune = 3;
    p.letter = 3;
    assert(!daybreak_ready(&p));
    p.letter = DELIVERED;
    p.spared = 0xff; /* bits 5..7 never block and never substitute */
    assert(daybreak_ready(&p));
    p.spared = (uint8_t)(ALL_KEEPERS & ~BIT(VESPER)); /* one spare short */
    assert(!daybreak_ready(&p));
    before = p;
    assert(!daybreak_ready(&p));
    assert(!memcmp(&before, &p, sizeof p)); /* no mutation on false */

    memset(&p, 0, sizeof p);
    p.tune = 3;
    p.letter = DELIVERED;
    p.progress = (uint8_t)(CACHE_ROOMS | MEMORY_FLAGS);
    p.spared = ALL_KEEPERS;
    assert(daybreak_ready(&p));

    game_init();
    puts("ok: Daybreak five-prerequisite matrix, Stay override, charm and mode independence, NULL and purity");
}

/* Phase 11: the sixth ending through two real peaceful playthroughs -
   the scripted route, and the same route collecting the three Echoes
   last in reverse order. The final choice writes no Player byte, the
   archive keeps bit 5, and the mid-route checkpoint still loads. */
static void daybreak_route(void) {
    Player loaded;

    /* No game_init here: like the routes above, this run inherits the
       title flow (and its INSTANT text mode) from the previous group. */
    play_full(STORY_KEEPERS, true, false, true, false, DAYBREAK);
    assert(game.scene == TITLE);
    assert(game.p.letter == DELIVERED && game.p.tune == 3);
    assert((game.p.progress & CACHE_ROOMS) == CACHE_ROOMS);
    assert((game.p.progress & MEMORY_FLAGS) == MEMORY_FLAGS);
    assert(game.p.spared == STORY_KEEPERS && game.p.cleared == STORY_KEEPERS);
    assert(game.archive_mask & BIT(DAYBREAK));
    /* The final choice changed no Player byte. */
    assert(!memcmp(&before_final, &game.p, sizeof before_final));
    /* The mid-route checkpoint still loads. */
    assert(save_load(&loaded) == READY);

    /* Second order: the Echoes collected last, Dawn then Lantern then
       Keel, with deterministic inputs throughout. */
    play_full(STORY_KEEPERS, true, false, true, true, DAYBREAK);
    assert(game.scene == TITLE);
    assert(game.p.letter == DELIVERED && game.p.tune == 3);
    assert((game.p.progress & CACHE_ROOMS) == CACHE_ROOMS);
    assert((game.p.progress & MEMORY_FLAGS) == MEMORY_FLAGS);
    assert(game.p.spared == STORY_KEEPERS && game.p.cleared == STORY_KEEPERS);
    assert(game.archive_mask & BIT(DAYBREAK));
    assert(!memcmp(&before_final, &game.p, sizeof before_final));
    assert(save_load(&loaded) == READY);

    game_init();
    puts("ok: Daybreak full route, reverse-order Echoes, untouched Player, live checkpoint");
}

void test_progress(void);
void test_fifth(void);
void test_charm_save(void);
void test_daybreak(void);

/* Phase 12: Glass Shoal as world data - the eighth room entry, its
   reciprocal landing in rooms[] alone, the shared Vesper gate, the
   keeper/journal/atlas views for the optional sixth keeper, the
   bounded portrait mapping and the shoal objective. Pure helpers
   over the authoritative tables; no rendering. */
static void shoal_world(void) {
    uint8_t peer;
    bool shut;
    Player p = {0};

    /* The connection lives only in rooms[]: Crown's east landing is
       the shoal, the shoal's west landing is the crown, and every
       other exit keeps its 1.0 meaning. */
    assert(rooms[CROWN].exit[EAST] == SHOAL && rooms[SHOAL].exit[WEST] == CROWN);
    assert(rooms[SHOAL].exit[EAST] == SEALED && rooms[SHOAL].exit[NORTH] == SEALED &&
           rooms[SHOAL].exit[SOUTH] == SEALED);
    assert(!strcmp(rooms[SHOAL].name, "Glass Shoal"));
    assert(rooms[SHOAL].keeper == MORROW && rooms[CROWN].keeper == VESPER);
    assert(rooms[BEACH].keeper == KEEPERS && rooms[LOCKS].keeper == CLACK &&
           rooms[WOOD].keeper == BRIAR && rooms[GROTTO].keeper == NIB &&
           rooms[STAIR].keeper == GALE);

    /* The shared gate: shut until Vesper is resolved, answerable
       from either side of the passage, open for both outcomes. */
    assert(world_exit_locked(CROWN, EAST, &p));
    assert(!world_exit_locked(SHOAL, WEST, &p)); /* inside: leaving is free */
    assert(atlas_link(&p, CROWN, EAST, &peer, &shut) && peer == SHOAL && shut);
    p.cleared = BIT(VESPER);
    assert(!world_exit_locked(CROWN, EAST, &p));
    assert(atlas_link(&p, CROWN, EAST, &peer, &shut) && !shut);
    p.cleared = (uint8_t)(BIT(VESPER) | BIT(MORROW));
    assert(atlas_link(&p, CROWN, EAST, &peer, &shut) && !shut);
    p.spared = BIT(MORROW);
    assert(atlas_link(&p, CROWN, EAST, &peer, &shut) && !shut);

    /* Keeper views: the shoal light follows the optional keeper, the
       journal reads all three states, unknown inputs fail closed. */
    p.cleared = p.spared = 0;
    assert(atlas_keeper(&p, SHOAL) == ATLAS_OPEN);
    assert(journal_keeper_state(&p, MORROW) == JOURNAL_UNRESOLVED);
    p.cleared = (uint8_t)(BIT(VESPER) | BIT(MORROW));
    assert(atlas_keeper(&p, SHOAL) == ATLAS_BEATEN);
    assert(journal_keeper_state(&p, MORROW) == JOURNAL_DEFEATED);
    p.spared = BIT(MORROW);
    assert(atlas_keeper(&p, SHOAL) == ATLAS_SPARED);
    assert(journal_keeper_state(&p, MORROW) == JOURNAL_SPARED);
    assert(journal_keeper_state(NULL, MORROW) == JOURNAL_UNKNOWN);
    assert(journal_keeper_state(&p, KEEPERS) == JOURNAL_UNKNOWN);
    assert(atlas_keeper(&p, ROOM_COUNT) == ATLAS_NONE);
    assert(atlas_keeper(NULL, SHOAL) == ATLAS_NONE);

    /* The portrait mapping is the bounded central table: five
       original sprites in id order plus the appended shore bird. */
    assert(keeper_sprite(CLACK) == CRAB && keeper_sprite(BRIAR) == DEER);
    assert(keeper_sprite(NIB) == SQUID && keeper_sprite(GALE) == HERON);
    assert(keeper_sprite(VESPER) == DRAGON && keeper_sprite(MORROW) == GLASSBIRD);
    assert(keeper_sprite(KEEPERS) == STONE && keeper_sprite(UINT8_MAX) == STONE);

    /* The optional objective never replaces a main-story one. */
    new_game();
    game.p.room = SHOAL;
    assert(!strcmp(objective(), "Meet Morrow"));
    game.p.cleared = (uint8_t)(BIT(VESPER) | BIT(MORROW));
    assert(!strcmp(objective(), "West to Bell Crown"));
    game.p.room = CROWN;
    game.p.cleared = 0;
    assert(!strcmp(objective(), "Face Vesper"));
    game.p.cleared = BIT(VESPER);
    assert(!strcmp(objective(), "Touch the Bell"));

    game_init();
    puts("ok: shoal room data, shared Vesper gate, keeper views, portraits and objective");
}

/* Phase 12: the optional sixth keeper through the existing battle
   system only - stats, deterministic patterns, a wrong ACT that
   costs no trust, premature mercy, retreat, defeat and the peaceful
   route, with no reward beyond the one bit. */
static void morrow_battle(void) {
    new_game();
    game.settings = INSTANT;

    /* The entry itself: bounds, stats and the shared guards. */
    assert(enemies[MORROW].hp == 44 && enemies[MORROW].power == 5);
    assert(enemies[MORROW].steps == 3 && enemies[MORROW].order == 2);
    game.battle.id = KEEPERS;
    assert(!battle_ready(COMMAND));
    battle_start(MORROW);
    assert(battle_ready(COMMAND) && game.battle.hp == 44 && !game.battle.trust);

    /* The patterns reuse the existing deterministic ones and cycle
       with the shared turn counter. */
    soul_begin();
    assert(game.battle.soul.pattern == STORM && game.battle.soul.limit == 164);
    soul_begin();
    assert(game.battle.soul.pattern == QUILLS);
    soul_begin();
    assert(game.battle.soul.pattern == STORM && !game.battle.turn);

    /* A wrong ACT costs no trust and records nothing. */
    dodge(); /* soul_begin opens the dodge; take no hits */
    assert(game.scene == COMMAND && game.p.hp == 20);
    tap(RIGHT); tap(OK); tap(RIGHT); tap(OK);
    assert(game.scene == RESPONSE && !game.battle.trust);
    assert(!game.p.cleared && !game.p.spared);
    tap(OK);
    dodge();
    assert(game.scene == COMMAND && game.p.hp == 20);
    assert(game.row == 1); /* the ACT command is still selected */

    /* Premature mercy only points at the real path. */
    tap(LEFT); tap(LEFT); /* wrap to the MERCY row */
    assert(game.row == 3);
    tap(OK); tap(OK); tap(OK);
    assert(game.scene == COMMAND && game.row == 3 &&
           !game.p.cleared && !game.p.spared);

    /* Retreat: Morrow is not Vesper, so the second mercy row leaves
       with the undertow and records nothing. */
    tap(OK); tap(RIGHT); tap(OK);
    assert(game.scene == RESPONSE);
    tap(OK);
    assert(game.scene == FIELD && !game.p.cleared && !game.p.spared);

    /* The peaceful route on the real field: reach the shoal with
       Vesper resolved, spare the warden, never farm it back. */
    game_init();
    new_game();
    game.settings = INSTANT;
    game.p.cleared = STORY_KEEPERS;
    game.p.room = SHOAL;
    game.p.x = 104;
    game.p.y = 104;
    uint8_t mask = game.archive_mask;
    settle(MORROW, true);
    assert(game.p.cleared == ALL_KEEPERS && game.p.spared == BIT(MORROW));
    assert(game.archive_mask == mask);

    /* The defeat route on a fresh shoal: same encounter, one bit. */
    game_init();
    new_game();
    game.settings = INSTANT;
    game.p.cleared = STORY_KEEPERS;
    game.p.room = SHOAL;
    game.p.x = 104;
    game.p.y = 104;
    settle(MORROW, false);
    assert(game.p.cleared == ALL_KEEPERS && !game.p.spared);

    game_init();
    puts("ok: Morrow stats, patterns, wrong ACT, mercy, retreat, defeat and spare");
}

/* Phase 12: endings stay exactly the Phase 11 six - with Phase 14's
   Tidelight appended as id 6. Both masks are pinned, every older
   ending decision depends only on the five story bits, Daybreak still
   ignores Morrow, and the archive holds seven ending bits. */
static void story_ending_compat(void) {
    assert(STORY_KEEPERS == 0x1f && ALL_KEEPERS == 0x3f);
    assert(BIT(KEEPERS) - 1 == ALL_KEEPERS && STORY_KEEPERS < ALL_KEEPERS);
    assert(ENDING_COUNT == 7 && ARCHIVE_VALID_MASK == 0x7f);
    assert((BIT(ENDING_COUNT) - 1) == ARCHIVE_VALID_MASK);
    game_init();
    assert(!game.archive_mask); /* a fresh install has archived nothing */

    /* Exhaustive: for every story subset, adding or removing the
       optional sixth bit never changes the chosen ending. The helper
       drives the real FINAL choice and mirrors the story-only rule,
       so a production path that read Morrow would fail here. */
    for (uint8_t story = 0; story <= STORY_KEEPERS; ++story) {
        final_choice(MEMORY_FLAGS, story, false);
        final_choice(MEMORY_FLAGS, (uint8_t)(story | BIT(MORROW)), false);
        final_choice(0, story, true);
        final_choice(0, (uint8_t)(story | BIT(MORROW)), true);
    }

    /* Daybreak keeps the five Phase 11 conditions and never reads
       Morrow: all six spared is ready, Morrow alone is not. */
    Player p = {0};
    p.tune = 3;
    p.letter = DELIVERED;
    p.progress = (uint8_t)(CACHE_ROOMS | MEMORY_FLAGS);
    p.cleared = p.spared = STORY_KEEPERS;
    assert(daybreak_ready(&p));
    p.cleared = p.spared = ALL_KEEPERS;
    assert(daybreak_ready(&p));
    p.cleared = p.spared = BIT(MORROW);
    assert(!daybreak_ready(&p));
    p.cleared = p.spared = 0;
    assert(!daybreak_ready(&p));
    assert(!daybreak_ready(NULL));

    game_init();
    puts("ok: story masks pinned, endings ignore Morrow, Daybreak five conditions, seven endings");
}

/* Phase 13: shared setup - a Tideglass-wearing, Echo-carrying player
   standing at the Shoal spawn, stepped up onto the tile centre that
   walk_to() requires. Morrow stays unresolved unless a test says so. */
static void song_setup(void) {
    new_game();
    game.settings = INSTANT;
    game.p.cleared = STORY_KEEPERS; /* a legal save state: the full story chain */
    game.p.progress = MEMORY_FLAGS;
    game.p.charm = TIDEGLASS;
    game.p.tune = 3; /* BRIAR's gate: every cleared chain rings all three */
    game.p.letter = DELIVERED;
    game.p.room = SHOAL;
    game.p.x = 8;
    game.p.y = 80;
    for (int i = 0; i < 4; ++i) step(UP);
    assert(game.scene == FIELD && (game.p.x & 15) == 8 && (game.p.y & 15) == 8);
    assert(game.shoal_step == 0);
}

/* Player equality apart from the two bytes this test's own walks
   change: the song and the battle must write no other field. */
static bool player_unchanged(const Player *a, const Player *b) {
    Player ca = *a, cb = *b;
    ca.x = cb.x = 0;
    ca.y = cb.y = 0;
    return !memcmp(&ca, &cb, sizeof ca);
}

/* Run the full Keel -> Lantern -> Dawn song through real field
   interactions; returns with resonance sung. */
static void sing_song(void) {
    visit(POOL_KEEL);
    visit(POOL_LANTERN);
    assert(game.shoal_step == 2);
    visit(SHORE_DAWN);
    assert(game.shoal_step == 0 && (game.p.progress & SHOAL_RESONANCE));
}

/* Phase 13: the Glass Song's pure rules - the runtime bit contract
   beside world.c's static asserts, the prerequisite helper, and the
   REAL final-choice interaction proving resonance changes no ending. */
static uint8_t ring_res(uint8_t memories, uint8_t spared, uint8_t caches,
                        uint8_t charm, bool stay) {
    game_init();
    new_game();
    game.p.progress |= (uint8_t)(memories | caches | SHOAL_RESONANCE);
    game.p.spared = spared;
    game.p.cleared = spared; /* spared implies cleared */
    game.p.letter = DELIVERED;
    game.p.tune = 3;
    game.p.charm = charm;
    return ring_state(stay);
}

static void resonance_rules(void) {
    Player p, before;
    static const uint8_t mb[3] = {MEMORY_KEEL, MEMORY_LANTERN, MEMORY_DAWN};

    /* The progress-bit contract, pinned at runtime next to the
       _Static_asserts in world.c. */
    assert(CACHE_ROOMS == 0x33 && MEMORY_FLAGS == 0x4c);
    assert(SHOAL_RESONANCE == 0x80 && PROGRESS_FLAGS == 0xff);
    assert(!(CACHE_ROOMS & MEMORY_FLAGS) &&
           !(CACHE_ROOMS & SHOAL_RESONANCE) &&
           !(MEMORY_FLAGS & SHOAL_RESONANCE));
    assert(ENDING_COUNT == 7 && ARCHIVE_VALID_MASK == 0x7f);
    assert((BIT(ENDING_COUNT) - 1) == ARCHIVE_VALID_MASK);

    /* NULL fails, and the helper never writes the Player it reads. */
    assert(!resonance_ready(NULL));

    /* All eight Echo combinations: only all three qualify, and only
       with Tideglass worn, inside the Shoal, before the song is sung.
       Morrow unresolved, defeated or spared never matters. */
    for (uint8_t m = 0; m < 8; ++m) {
        memset(&p, 0, sizeof p);
        for (uint8_t i = 0; i < 3; ++i)
            if (m & (uint8_t)(1u << i)) p.progress |= mb[i];
        p.room = SHOAL;
        p.charm = TIDEGLASS;
        assert(resonance_ready(&p) == (m == 7));
        p.cleared = BIT(MORROW);
        assert(resonance_ready(&p) == (m == 7));
        p.cleared = 0;
        p.spared = BIT(MORROW);
        assert(resonance_ready(&p) == (m == 7));
        p.spared = 0;
        if (m == 7) {
            before = p;
            assert(resonance_ready(&p));
            assert(!memcmp(&before, &p, sizeof p)); /* pure */
            p.charm = NONE;
            assert(!resonance_ready(&p));
            p.charm = SHELL;
            assert(!resonance_ready(&p));
            p.charm = LENS;
            assert(!resonance_ready(&p));
            p.charm = TIDEGLASS;
            p.room = CROWN;
            assert(!resonance_ready(&p));
            p.room = BEACH;
            assert(!resonance_ready(&p));
            p.room = ROOM_COUNT; /* invalid room fails closed */
            assert(!resonance_ready(&p));
            p.room = SHOAL;
            p.progress |= SHOAL_RESONANCE;
            assert(!resonance_ready(&p)); /* already sung */
        }
    }

    /* Difficulty, HP, inventory, caches, letter, chimes and endings
       are never read by the prerequisite. */
    memset(&p, 0, sizeof p);
    p.progress = MEMORY_FLAGS;
    p.room = SHOAL;
    p.charm = TIDEGLASS;
    p.hp = 1;
    p.tune = 3;
    p.letter = DELIVERED;
    assert(resonance_ready(&p));
    game_init();
    new_game();
    game.settings = TEMPEST;
    game.p.progress = MEMORY_FLAGS;
    game.p.room = SHOAL;
    game.p.charm = TIDEGLASS;
    assert(resonance_ready(&game.p));
    game.settings = GENTLE;
    assert(resonance_ready(&game.p));

    /* The real final choice with bit 7 set. Phase 14: the full five
       conditions plus Morrow and the resonance is now the seventh
       ending (whatever charm is worn), while every other combination
       is exactly the Phase 11 answer - and Stay still always watches. */
    assert(ring_res(MEMORY_FLAGS, ALL_KEEPERS, CACHE_ROOMS, TIDEGLASS, false) == TIDELIGHT);
    assert(ring_res(MEMORY_FLAGS, ALL_KEEPERS, CACHE_ROOMS, TIDEGLASS, true) == WATCH);
    assert(ring_res(MEMORY_FLAGS, ALL_KEEPERS, CACHE_ROOMS, NONE, false) == TIDELIGHT);
    assert(ring_res(MEMORY_FLAGS, STORY_KEEPERS, CACHE_ROOMS, TIDEGLASS, false) == DAYBREAK);
    assert(ring_res(MEMORY_FLAGS, STORY_KEEPERS, CACHE_ROOMS, NONE, false) == DAYBREAK);
    assert(ring_res(MEMORY_FLAGS, ALL_KEEPERS, 0, TIDEGLASS, false) == REMEMBRANCE);
    assert(ring_res(MEMORY_FLAGS, ALL_KEEPERS, 0, NONE, false) == REMEMBRANCE);
    assert(ring_res(MEMORY_FLAGS, BIT(NIB), CACHE_ROOMS, TIDEGLASS, false) == ECHO);
    assert(ring_res(MEMORY_FLAGS, 0, CACHE_ROOMS, TIDEGLASS, false) == SILENCE);
    assert(ring_res(0, ALL_KEEPERS, CACHE_ROOMS, TIDEGLASS, false) == CHORUS);
    assert(ring_res(0, 0, 0, TIDEGLASS, false) == SILENCE);
    assert(ring_res(MEMORY_FLAGS, STORY_KEEPERS, CACHE_ROOMS, TIDEGLASS, true) == WATCH);

    /* daybreak_ready itself ignores the resonance bit and Morrow. */
    memset(&p, 0, sizeof p);
    p.spared = STORY_KEEPERS;
    p.progress = (uint8_t)(MEMORY_FLAGS | CACHE_ROOMS);
    p.letter = DELIVERED;
    p.tune = 3;
    assert(daybreak_ready(&p));
    p.progress |= SHOAL_RESONANCE;
    assert(daybreak_ready(&p));
    p.spared = (uint8_t)(STORY_KEEPERS | BIT(MORROW));
    assert(daybreak_ready(&p)); /* Morrow stays optional */
    p.spared = BIT(MORROW);
    assert(!daybreak_ready(&p));
    p.spared = STORY_KEEPERS;
    p.progress = (uint8_t)(CACHE_ROOMS | SHOAL_RESONANCE); /* no Echoes */
    assert(!daybreak_ready(&p));

    game_init();
    puts("ok: resonance bits and helper, prerequisites fail closed, endings and Daybreak unchanged");
}

/* Phase 13: the real sequence through actual field interactions -
   order, one-step-at-a-time advancement, wrong-order recovery,
   fail-closed prerequisites and the one-time grant. */
static void resonance_sequence(void) {
    Player before;
    uint8_t hp0;

    song_setup();

    /* Wrong order first: Lantern alone and Dawn alone scatter. */
    visit(POOL_LANTERN);
    assert(game.scene == FIELD && game.shoal_step == 0);
    visit(SHORE_DAWN);
    assert(game.shoal_step == 0);
    assert(!(game.p.progress & SHOAL_RESONANCE));

    /* Keel advances exactly one step; Keel again while waiting for
       Lantern resets instead of counting. */
    visit(POOL_KEEL);
    assert(game.shoal_step == 1);
    visit(POOL_KEEL);
    assert(game.shoal_step == 0);

    /* Correct retry, then Dawn before Lantern resets. */
    visit(POOL_KEEL);
    assert(game.shoal_step == 1);
    visit(SHORE_DAWN);
    assert(game.shoal_step == 0);
    visit(POOL_KEEL);
    visit(POOL_LANTERN);
    assert(game.shoal_step == 2);
    visit(POOL_KEEL); /* wrong station at step 2 resets */
    assert(game.shoal_step == 0);

    /* The full correct run completes and grants exactly once. */
    before = game.p;
    hp0 = game.p.hp;
    assert(max_hp(&game.p) == 30 && hp0 == 20); /* five story keepers */
    sing_song();
    assert(game.p.progress == (uint8_t)(before.progress | SHOAL_RESONANCE));
    assert(max_hp(&game.p) == 32);   /* +2 exactly */
    assert(game.p.hp == hp0 + 2);    /* the two new HP restored */
    assert(game.p.cleared == before.cleared && game.p.spared == before.spared);
    assert(game.p.charm == before.charm && game.p.stock[0] == before.stock[0] &&
           game.p.stock[1] == before.stock[1]);
    /* The song itself never moves the player - only this test's own
       walk_to() calls do - and it never touches the room. */
    assert(game.p.room == before.room);
    assert(game.p.letter == before.letter && game.p.tune == before.tune);

    /* Re-interactions never grant another reward or move the counter. */
    visit(POOL_KEEL);
    visit(POOL_LANTERN);
    visit(SHORE_DAWN);
    assert(game.shoal_step == 0 && (game.p.progress & SHOAL_RESONANCE));
    assert(max_hp(&game.p) == 32 && game.p.hp == hp0 + 2);

    /* Missing Tideglass fails closed and resets a partial sequence. */
    song_setup();
    visit(POOL_KEEL);
    assert(game.shoal_step == 1);
    game.p.charm = NONE;
    visit(POOL_LANTERN);
    assert(game.shoal_step == 0 && !(game.p.progress & SHOAL_RESONANCE));

    /* Switching away from Tideglass mid-sequence: the next puzzle
       interaction resets and explains (the message names Tideglass). */
    song_setup();
    visit(POOL_KEEL);
    game.p.charm = SHELL;
    visit(POOL_LANTERN);
    assert(game.scene == FIELD && game.shoal_step == 0);
    assert(game.talk.page && strstr(game.talk.page, "Tideglass"));
    assert(!(game.p.progress & SHOAL_RESONANCE));

    /* Missing Echoes fails closed with the count named, no mutation. */
    song_setup();
    game.p.progress &= (uint8_t)~MEMORY_DAWN;
    before = game.p;
    visit(POOL_KEEL);
    assert(game.shoal_step == 0 && player_unchanged(&before, &game.p));
    assert(game.talk.page && strstr(game.talk.page, "Echoes"));

    /* Morrow's state never matters: identical songs with Morrow
       unresolved, defeated and spared. */
    for (uint8_t m = 0; m < 3; ++m) {
        song_setup();
        if (m) game.p.cleared = (uint8_t)(STORY_KEEPERS | BIT(MORROW));
        if (m == 2) game.p.spared = BIT(MORROW);
        uint8_t cap0 = max_hp(&game.p);
        Player base = game.p;
        sing_song();
        assert(max_hp(&game.p) == (uint8_t)(cap0 + 2));
        assert(game.p.cleared == base.cleared && game.p.spared == base.spared);
    }

    game_init();
    puts("ok: station order, one-step advances, wrong-order resets, fail-closed prerequisites, one-time grant");
}

/* Phase 13: the exact +2 reward - before/after maximum and current HP,
   the cap, Keeper ladder interaction, Morrow's irrelevance, save
   round-trip and rejected HP values. */
static void resonance_reward(void) {
    Player loaded;
    uint8_t cap0;

    /* Damaged player: +2 to both maximum and current HP. */
    song_setup();
    game.p.hp = 5;
    cap0 = max_hp(&game.p);
    assert(cap0 == 30 && game.p.hp == 5); /* 20 + 2*5 story keepers */
    sing_song();
    assert(max_hp(&game.p) == 32);
    assert(game.p.hp == 7);

    /* At full health the two new HP fill to the new maximum. */
    song_setup();
    game.p.hp = max_hp(&game.p);
    cap0 = game.p.hp;
    sing_song();
    assert(max_hp(&game.p) == (uint8_t)(cap0 + 2));
    assert(game.p.hp == cap0 + 2); /* capped at, never over, the max */

    /* Morrow's clear/spare bits do not change the amount: the ladder
       counts them like any keeper, the song still adds exactly two. */
    song_setup();
    game.p.cleared = (uint8_t)(STORY_KEEPERS | BIT(MORROW)); /* all six keepers */
    game.p.spared = BIT(MORROW);
    cap0 = max_hp(&game.p); /* 20 + 2*6 */
    assert(cap0 == 32);
    assert(game.p.hp == 20);
    sing_song();
    assert(max_hp(&game.p) == 34);
    assert(game.p.hp == 22); /* 20 + the two new HP */

    /* Saving and loading preserves the extra maximum and the flag. */
    assert(save_write(&game.p));
    assert(save_load(&loaded) == READY);
    assert(loaded.progress & SHOAL_RESONANCE);
    assert(max_hp(&loaded) == 34 && loaded.hp == 22);
    /* Invalid HP values are still rejected against the NEW maximum. */
    loaded.hp = 35;
    assert(!save_write(&loaded));
    loaded.hp = 34;
    assert(save_write(&loaded)); /* at the maximum is legal */
    loaded.hp = 0;
    assert(!save_write(&loaded));
    loaded.hp = 34;
    assert(save_load(&loaded) == READY && loaded.hp == 34);

    /* Never farmable: another pass changes nothing. */
    uint8_t cap1 = max_hp(&game.p), hp1 = game.p.hp;
    visit(POOL_KEEL);
    assert(game.shoal_step == 0);
    assert(max_hp(&game.p) == cap1 && game.p.hp == hp1);

    game_init();
    puts("ok: exact +2 maximum and HP, cap at new max, Morrow irrelevant, save round-trip, HP bounds");
}

/* Phase 13: the transient sequence's lifetime - dialogue, pause,
   Morrow's battle, room crossings, title, Continue and New Game -
   plus the impossible-counter guard and the fact that no partial
   progress is ever stored in the Player. */
static void resonance_state(void) {
    /* Survives pause/resume and ordinary dialogue. */
    song_setup();
    visit(POOL_KEEL);
    assert(game.shoal_step == 1);
    tap(CLEAR);
    assert(game.scene == PAUSED);
    tap(BACK);
    assert(game.scene == FIELD && game.shoal_step == 1);
    walk_to(BOARD);
    tap(OK);
    assert(game.scene == TALK);
    while (game.scene == TALK) tap(OK);
    assert(game.scene == FIELD && game.shoal_step == 1);

    /* Survives Morrow's battle and the return to the Shoal. */
    Player before = game.p;
    visit(KEEPER);
    assert(game.scene == COMMAND && game.battle.id == MORROW);
    tap(LEFT); /* wrap to the MERCY row */
    assert(game.row == 3);
    tap(OK); tap(RIGHT); tap(OK); /* retreat */
    assert(game.scene == RESPONSE);
    tap(OK);
    assert(game.scene == FIELD && game.p.room == SHOAL);
    assert(game.shoal_step == 1);
    assert(player_unchanged(&before, &game.p)); /* battle wrote nothing */

    /* Crossing any doorway resets; re-entering starts at zero. */
    door(EXIT_W, CROWN);
    assert(game.shoal_step == 0);
    door(EXIT_E, SHOAL);
    assert(game.shoal_step == 0 && game.p.room == SHOAL);

    /* New Game resets everything, including a sung song. */
    visit(POOL_KEEL);
    assert(game.shoal_step == 1);
    new_game();
    assert(game.shoal_step == 0 && !(game.p.progress & SHOAL_RESONANCE));

    /* A completed song survives the title, but the sequence restarts;
       Continue loads the flag and starts the counter at zero. */
    song_setup();
    sing_song();
    assert(game.p.progress & SHOAL_RESONANCE);
    assert(save_write(&game.p));
    title_screen();
    assert(game.shoal_step == 0 && (game.p.progress & SHOAL_RESONANCE));
    assert(game.scene == TITLE && game.save_state >= READY);
    tap(OK); /* Continue */
    assert(game.scene == FIELD && (game.p.progress & SHOAL_RESONANCE));
    assert(game.shoal_step == 0 && max_hp(&game.p) == 32);

    /* Partial progress never reaches the Player byte. */
    song_setup();
    before = game.p;
    visit(POOL_KEEL);
    visit(POOL_LANTERN);
    assert(game.shoal_step == 2);
    assert(player_unchanged(&before, &game.p));

    /* An impossible counter is clamped before it can matter. */
    game.shoal_step = 200;
    visit(POOL_KEEL);
    assert(game.shoal_step == 1); /* clamped to 0, then Keel matched */
    game.shoal_step = 7;
    visit(POOL_LANTERN);
    assert(game.shoal_step == 0); /* clamped, then wrong-station reset */

    game_init();
    puts("ok: sequence lifetime across dialogue, pause, battle, crossings, title and Continue");
}

/* Phase 14: a full-completion Player for the pure rule and the
   combinations - the five keepers kept, all three Echoes remembered,
   every cache opened, the letter delivered, all three chimes tuned,
   Morrow spared and the Glass Song already sung. */
static void seventh_full(Player *p) {
    memset(p, 0, sizeof *p);
    p->progress = (uint8_t)(MEMORY_FLAGS | CACHE_ROOMS | SHOAL_RESONANCE);
    p->cleared = p->spared = ALL_KEEPERS;
    p->letter = DELIVERED;
    p->tune = 3;
}

/* Phase 14: the seventh ending's pure rule - seven conditions, one
   Player read, no writes, and the two optional parts that separate it
   from Daybreak. */
static void tidelight_rules(void) {
    Player p, before;

    /* NULL means no player, so no. */
    assert(!tidelight_ready(NULL));

    seventh_full(&p);
    assert(tidelight_ready(&p));
    assert(daybreak_ready(&p)); /* a strict superset of Daybreak's five */
    before = p;
    assert(tidelight_ready(&p) && tidelight_ready(&p));
    assert(!memcmp(&before, &p, sizeof p)); /* the helper never writes */

    /* Each of the seven conditions, dropped one at a time from full:
       the five core conditions and the two optional parts all fail
       closed, one broken link at a time. */
    p.spared = (uint8_t)(ALL_KEEPERS & ~BIT(VESPER));
    assert(!tidelight_ready(&p));
    seventh_full(&p);
    p.progress = (uint8_t)((MEMORY_FLAGS | CACHE_ROOMS | SHOAL_RESONANCE) & ~MEMORY_DAWN);
    assert(!tidelight_ready(&p));
    seventh_full(&p);
    p.progress = (uint8_t)((MEMORY_FLAGS | CACHE_ROOMS | SHOAL_RESONANCE) & ~BIT(BEACH));
    assert(!tidelight_ready(&p));
    seventh_full(&p);
    p.letter = CARRIED;
    assert(!tidelight_ready(&p));
    seventh_full(&p);
    p.tune = 2;
    assert(!tidelight_ready(&p));

    /* Morrow alone and resonance alone each stay at Daybreak's five:
       only the pair lifts the ending, and daybreak_ready itself never
       moves for any of the four states. */
    for (uint8_t m = 0; m < 2; ++m)
        for (uint8_t r = 0; r < 2; ++r) {
            seventh_full(&p);
            if (!m) p.cleared = p.spared = STORY_KEEPERS;
            if (!r) p.progress = (uint8_t)(MEMORY_FLAGS | CACHE_ROOMS);
            bool seven = m && r;
            assert(tidelight_ready(&p) == seven);
            assert(daybreak_ready(&p));
            /* The real choice agrees with the helper in every state. */
            if (r)
                assert(ring_res(MEMORY_FLAGS,
                                m ? ALL_KEEPERS : STORY_KEEPERS,
                                CACHE_ROOMS, TIDEGLASS, false) ==
                       (seven ? TIDELIGHT : DAYBREAK));
            else
                assert(ring(MEMORY_FLAGS, m ? ALL_KEEPERS : STORY_KEEPERS,
                            DELIVERED, CACHE_ROOMS, 3, false) ==
                       (seven ? TIDELIGHT : DAYBREAK));
        }

    game_init();
    puts("ok: Tidelight seven conditions, NULL, no mutation, optional-pair matrix");
}

/* Walk the four real caches from anywhere on the map: the production
   chest interactions, room by room, exactly as the long routes do. */
static void open_all_caches(void) {
    door(EXIT_W, CROWN); door(EXIT_S, STAIR); visit(CACHE);
    door(EXIT_S, QUAY); door(EXIT_E, GROTTO); visit(CACHE);
    door(EXIT_W, QUAY); door(EXIT_W, LOCKS); visit(CACHE);
    door(EXIT_W, BEACH); visit(CACHE);
    assert((game.p.progress & CACHE_ROOMS) == CACHE_ROOMS);
    door(EXIT_E, LOCKS); door(EXIT_E, QUAY);
    door(EXIT_N, STAIR); door(EXIT_N, CROWN);
    assert(game.p.room == CROWN);
}

/* Stand at the Crown bell and ring it for real: the decision itself
   must not move or rewrite a single Player byte, and the ending is
   recorded before the ending screen exists. */
static uint8_t ring_bell(void) {
    Player snapshot;
    visit(BELL); tap(BACK);
    assert(game.scene == FIELD);
    visit(BELL);
    snapshot = game.p;
    tap(OK);
    assert(game.scene == ENDING && game.end_origin == END_LIVE &&
           game.end_stored);
    assert(!memcmp(&snapshot, &game.p, sizeof snapshot));
    return game.ending;
}

/* Phase 14: one full run to the seventh ending through the real
   interactions - Morrow spared on the shoal, the three stations sung,
   every cache opened and the bell rung - plus the same run with the
   optional keeper missing that must still ring Daybreak. */
static void tidelight_route(void) {
    Player mid, loaded;

    /* Full completion, assembled through production interactions. */
    song_setup();
    game.p.spared = STORY_KEEPERS; /* the five were kept on the road */
    settle(MORROW, true);
    assert(game.p.cleared == ALL_KEEPERS &&
           game.p.spared == (STORY_KEEPERS | BIT(MORROW)));
    sing_song();
    assert(game.p.progress & SHOAL_RESONANCE);
    assert(save_write(&game.p)); /* a mid-route checkpoint */
    mid = game.p;
    open_all_caches();
    assert(ring_bell() == TIDELIGHT);
    assert(game.archive_mask & BIT(TIDELIGHT)); /* the seventh bit */
    /* The mid-route checkpoint still loads, byte for byte apart from
       the walk the test itself performed. */
    assert(save_load(&loaded) == READY);
    assert(player_unchanged(&mid, &loaded));

    /* The same run with Morrow never resolved: Daybreak's five still
       hold, and the bell rings Daybreak exactly as before. */
    song_setup();
    game.p.spared = STORY_KEEPERS;
    sing_song();
    open_all_caches();
    assert(ring_bell() == DAYBREAK);
    assert(game.archive_mask & BIT(DAYBREAK));

    game_init();
    puts("ok: Tidelight full route via stations and caches, untouched Player, Daybreak without the keeper");
}

/* Phase 14: the final choice's full priority matrix through the real
   TALK interaction - Stay first, then the seventh ending, then
   Daybreak, then the five older outcomes, all seven ids reachable. */
static void tidelight_final_choice(void) {
    /* Stay always watches, even at full completion. */
    assert(ring_res(MEMORY_FLAGS, ALL_KEEPERS, CACHE_ROOMS, TIDEGLASS, true) == WATCH);
    assert(ring(MEMORY_FLAGS, ALL_KEEPERS, DELIVERED, CACHE_ROOMS, 3, true) == WATCH);

    /* Full completion is the seventh ending. */
    assert(ring_res(MEMORY_FLAGS, ALL_KEEPERS, CACHE_ROOMS, TIDEGLASS, false) == TIDELIGHT);

    /* Missing either optional part falls straight through to
       Daybreak - the five core conditions still decide. */
    assert(ring_res(MEMORY_FLAGS, STORY_KEEPERS, CACHE_ROOMS, TIDEGLASS, false) == DAYBREAK);
    assert(ring(MEMORY_FLAGS, ALL_KEEPERS, DELIVERED, CACHE_ROOMS, 3, false) == DAYBREAK);

    /* Missing a core part falls to the older endings: no memories
       with every story keeper kept rings CHORUS, no caches or no
       chimes still ring REMEMBRANCE (the fifth ending needs only the
       echoes and the keepers), one kept keeper rings ECHO and no
       story keeper rings SILENCE - even with Morrow spared and the
       song sung. */
    assert(ring_res(0, ALL_KEEPERS, CACHE_ROOMS, TIDEGLASS, false) == CHORUS);
    assert(ring_res(MEMORY_FLAGS, STORY_KEEPERS, 0, TIDEGLASS, false) == REMEMBRANCE);
    assert(ring_res(MEMORY_FLAGS, (uint8_t)(BIT(NIB) | BIT(MORROW)),
                    CACHE_ROOMS, TIDEGLASS, false) == ECHO);
    assert(ring_res(MEMORY_FLAGS, BIT(MORROW), CACHE_ROOMS, TIDEGLASS, false) == SILENCE);
    assert(ring(MEMORY_FLAGS, STORY_KEEPERS, DELIVERED, CACHE_ROOMS, 2, false) == REMEMBRANCE);
    assert(ring(MEMORY_FLAGS, STORY_KEEPERS, CARRIED, CACHE_ROOMS, 3, false) == REMEMBRANCE);
    assert(ring(0, STORY_KEEPERS, DELIVERED, CACHE_ROOMS, 3, false) == CHORUS);
    assert(ring(MEMORY_FLAGS, 0, DELIVERED, CACHE_ROOMS, 3, false) == SILENCE);

    /* All seven ids were reached above: the six older meanings are
       unchanged and Tidelight appended. */
    game_init();
    puts("ok: final choice priority - Stay, Tidelight, Daybreak, then all six older endings");
}

/* Ring a full-completion state with an explicit charm and difficulty;
   the pure helpers are checked against the real interaction. */
static uint8_t ring_full(uint8_t spared, bool res, uint8_t charm, uint8_t settings) {
    game_init();
    new_game();
    game.settings = settings;
    game.p.progress = (uint8_t)(MEMORY_FLAGS | CACHE_ROOMS |
                                (res ? SHOAL_RESONANCE : 0));
    game.p.spared = spared;
    game.p.cleared = spared;
    game.p.letter = DELIVERED;
    game.p.tune = 3;
    game.p.charm = charm;
    assert(tidelight_ready(&game.p) == (res && (spared & BIT(MORROW))));
    assert(daybreak_ready(&game.p)); /* the five never move */
    return ring_state(false);
}

/* Phase 14: the seventh ending is independent of every setting - all
   four charms, all three difficulties, both optional parts. */
static void tidelight_combinations(void) {
    static const uint8_t wear[4] = {NONE, SHELL, LENS, TIDEGLASS};
    static const uint8_t modes[3] = {0, GENTLE, TEMPEST};
    Player p;

    for (uint8_t c = 0; c < 4; ++c)
        for (uint8_t d = 0; d < 3; ++d)
            for (uint8_t m = 0; m < 2; ++m)
                for (uint8_t r = 0; r < 2; ++r) {
                    uint8_t spared = (uint8_t)(STORY_KEEPERS |
                                               (m ? BIT(MORROW) : 0));
                    assert(ring_full(spared, r != 0, wear[c], modes[d]) ==
                           ((m && r) ? TIDELIGHT : DAYBREAK));
                }

    /* daybreak_ready itself is untouched by Phase 14 in all four
       optional states. */
    seventh_full(&p);
    assert(daybreak_ready(&p));
    p.spared = p.cleared = STORY_KEEPERS;
    assert(daybreak_ready(&p) && !tidelight_ready(&p));
    p.progress = (uint8_t)(MEMORY_FLAGS | CACHE_ROOMS);
    assert(daybreak_ready(&p) && !tidelight_ready(&p));
    p.spared = p.cleared = ALL_KEEPERS;
    assert(daybreak_ready(&p) && !tidelight_ready(&p));

    game_init();
    puts("ok: 4 charms x 3 difficulties x Morrow x resonance, Daybreak's five unchanged");
}

/* Phase 15, SF-15-001: every locked doorway names its own keeper.
   Bell Crown's east landing waits on Vesper; before the fix it claimed
   "Gale bars the stair." - wrong gate, wrong keeper. The three older
   gates keep their exact messages, and the footer target for a locked
   door stays the neutral "Locked gate". */
static void locked_door_messages(void) {
    static const struct {
        uint8_t room, dir;
        int x, y;
        const char *page;
    } gates[] = {
        {CROWN, EAST, 245, 80, "Vesper bars the east landing."},
        {STAIR, NORTH, 128, 12, "Gale bars the stair."},
        {LOCKS, EAST, 245, 80, "Clack holds the key."},
        {QUAY, NORTH, 128, 12, "Two voices open this lock.\nFind Briar south and Nib east."}
    };
    for (uint8_t i = 0; i < sizeof gates / sizeof gates[0]; ++i) {
        game_init();
        game.p = (Player){ .room = gates[i].room, .x = (uint8_t)gates[i].x,
                           .y = (uint8_t)gates[i].y, .hp = 20, .stock = {1, 0} };
        game.scene = FIELD;
        game.row = 0;
        game.redraw = FULL;
        world_step(0, OK);
        assert(game.scene == TALK);
        assert(game.talk.page && !strcmp(game.talk.page, gates[i].page));
        assert(strcmp(target_name((uint8_t)(EXIT_W + gates[i].dir)), "Locked gate") == 0);
    }
    /* Once Vesper is resolved the same doorway reads its destination. */
    game_init();
    game.p = (Player){ .room = CROWN, .x = 245, .y = 80, .hp = 20,
                       .cleared = BIT(VESPER), .stock = {1, 0} };
    assert(strcmp(target_name(EXIT_E), "Glass Shoal") == 0);
    game_init();
    puts("ok: each locked door names its own keeper, Crown included");
}

/* Phase 15, SF-15-002/003: prompt and interaction helpers fail safe
   on direct invalid inputs - sealed exits (was rooms[255], UBSan
   index out of bounds), unknown rooms, keeper-less rooms, the NULL
   boards[CROWN] hole, a chest outside the four cache rooms and a
   stray Tide Bell. nearby() never yields these pairs; the guards make
   the helpers themselves safe. */
static void invalid_input_safety(void) {
    game_init();
    game.p = (Player){ .room = BEACH, .x = 40, .y = 80, .hp = 20, .stock = {1, 0} };
    assert(strcmp(target_name(EXIT_W), "Sealed door") == 0);
    assert(strcmp(target_name(EXIT_S + 1), "Sealed door") == 0);
    assert(strcmp(target_name(200), "Sealed door") == 0);
    assert(target_name(EMPTY) && *target_name(EMPTY));
    assert(strcmp(target_name(KEEPER), "Inspect") == 0);
    game.p.room = 200;
    assert(strcmp(target_name(EXIT_E), "Inspect") == 0);
    assert(strcmp(target_name(EMPTY), "Inspect") == 0);

    game_init();
    game.p = (Player){ .room = CROWN, .x = 40, .y = 80, .hp = 20, .stock = {1, 0} };
    interact(BOARD);
    assert(game.scene == TALK && game.talk.page && *game.talk.page);

    game_init();
    game.p = (Player){ .room = BEACH, .x = 40, .y = 80, .hp = 20, .stock = {1, 0} };
    interact(KEEPER);
    assert(game.scene == TALK && game.talk.page &&
           !strcmp(game.talk.page, "No one is here."));

    game_init();
    game.p = (Player){ .room = QUAY, .x = 40, .y = 80, .hp = 20, .stock = {1, 0} };
    interact(CACHE);
    assert(game.scene == TALK && game.p.progress == 0);

    game_init();
    game.p = (Player){ .room = BEACH, .x = 40, .y = 80, .hp = 20, .stock = {1, 0} };
    interact(BELL);
    assert(game.scene == TALK);
    game.p.room = 200;
    interact(BOARD);
    assert(game.scene == TALK && game.talk.page && *game.talk.page);

    game_init();
    puts("ok: sealed exits, unknown rooms and stray tiles fail safely");
}


/* Phase 16, spawn fairness: every pattern's first volley must respect
   the soul's 10x10 collision box even when the player parks on the
   spawn site itself - a shot spawned inside the box had no reaction
   time (pre-fix: instant hit at tick 12). Parked at the wall, under
   a rain column, in a fan lane and on the orbit rail, in all three
   difficulty modes. */
static void spawn_fairness(void) {
    static const struct { uint8_t pattern; int x, y; } park[] = {
        {BREAKERS, 4, 8}, {CROSSWIND, 4, 8}, {STORM, 4, 8},
        {RAINFALL, 84, 4}, {QUILLS, 4, 44}, {DUAL, 4, 44},
        {ORBIT, 24, 44}
    };
    static const uint8_t modes[3] = {0, GENTLE, TEMPEST};
    for (uint8_t m = 0; m < 3; ++m) {
        for (uint8_t i = 0; i < sizeof park / sizeof park[0]; ++i) {
            new_game();
            game.settings = modes[m];
            battle_start(CLACK);
            soul_begin();
            Soul *s = &game.battle.soul;
            s->pattern = park[i].pattern;
            s->x = (uint8_t)park[i].x;
            s->y = (uint8_t)park[i].y;
            s->guard = 0;
            while (s->tick < 14) step(0); /* spawn at 12, plus two ticks */
            assert(s->count);             /* the volley really arrived */
            assert(game.p.hp == 20);      /* and could not touch a parked soul */
            for (uint8_t k = 0; k < s->count; ++k) {
                const Shot *p = &s->shots[k];
                assert((unsigned)(p->x - s->x + 5) > 10u ||
                       (unsigned)(p->y - s->y + 5) > 10u);
            }
        }
    }
    game_init();
    puts("ok: no shot spawns inside the soul's collision box - seven parks, three modes");
}

/* Phase 16, encounter sequencing: the published attack table is the
   contract for every keeper, trust phase-shifts the cycle so the
   barrage evolves during the fight, the turn counter wraps inside
   ATTACK_CYCLE, and every derived state still passes battle_ready. */
static void trust_rotation(void) {
    static const uint8_t want[KEEPERS][ATTACK_CYCLE] = {
        {BREAKERS, BREAKERS, RAINFALL}, {RAINFALL, BREAKERS, RAINFALL},
        {QUILLS, RAINFALL, QUILLS}, {CROSSWIND, DUAL, CROSSWIND},
        {ORBIT, STORM, DUAL}, {STORM, QUILLS, STORM}
    };
    int seen = 0;
    new_game();
    for (uint8_t id = 0; id < KEEPERS; ++id) {
        battle_start(id);
        const Enemy *e = &enemies[id];
        for (uint8_t t = 0; t <= e->steps; ++t) {
            for (uint8_t k = 0; k < ATTACK_CYCLE; ++k) {
                game.battle.turn = k;
                game.battle.trust = t;
                soul_begin();
                assert(game.battle.soul.pattern == want[id][(k + t) % ATTACK_CYCLE]);
                assert(battle_ready(DODGE) && battle_ready(COMMAND));
                seen |= BIT(game.battle.soul.pattern);
            }
        }
        /* Six real turns wrap the cycle back to its published order. */
        game.battle.trust = 0;
        game.battle.turn = 0;
        for (uint8_t k = 0; k < 6; ++k) {
            soul_begin();
            assert(game.battle.soul.pattern == want[id][k % ATTACK_CYCLE]);
            assert(game.battle.turn == (uint8_t)((k + 1) % ATTACK_CYCLE));
        }
    }
    assert(seen == (1 << PATTERNS) - 1);
    game_init();
    puts("ok: keeper attack tables, trust-rotated sequencing, turn wrap, resume-safe");
}

/* Phase 16, ACT and trust for all six keepers: a wrong first answer
   never moves trust and plays the keeper's own rebuke, the correct
   order fills every trust box, full trust preselects MERCY, and
   Spare clears and spares the keeper with the field restored. */
static void keeper_acts(void) {
    for (uint8_t id = 0; id < KEEPERS; ++id) {
        new_game();
        game.settings = INSTANT;
        battle_start(id);
        const Enemy *e = &enemies[id];
        /* Wrong first ACT (low bit of order is the first answer). */
        uint8_t wrong = (uint8_t)((e->order & 1) ^ 1);
        while (game.row != 1) tap(DOWN);
        tap(OK);
        while (game.row != wrong) tap(DOWN);
        tap(OK);
        assert(game.scene == RESPONSE && !game.battle.trust);
        assert(game.talk.page && !strcmp(game.talk.page, e->wrong));
        tap(OK);
        assert(game.scene == DODGE);
        dodge();
        assert(game.scene == COMMAND && !game.battle.trust);
        /* The keeper's own ACT order fills trust one step at a time. */
        for (uint8_t t = 0; t < e->steps; ++t) {
            uint8_t right = (uint8_t)((e->order >> t) & 1);
            while (game.row != 1) tap(DOWN);
            tap(OK);
            while (game.row != right) tap(DOWN);
            tap(OK);
            assert(game.scene == RESPONSE && game.battle.trust == t + 1);
            tap(OK);
            if (t + 1 < e->steps) {
                assert(game.scene == DODGE);
                dodge();
                assert(game.scene == COMMAND);
            } else assert(game.scene == COMMAND);
        }
        /* Full trust preselects MERCY; Spare finishes the encounter. */
        assert(game.row == 3 && game.battle.trust == e->steps);
        tap(OK);
        assert(game.scene == MERCY && !game.row);
        tap(OK);
        assert(game.scene == RESPONSE);
        tap(OK);
        assert(game.scene == FIELD);
        assert((game.p.cleared & BIT(id)) && (game.p.spared & BIT(id)));
        assert(game.p.hp == max_hp(&game.p));
    }
    game_init();
    puts("ok: six ACT orders, wrong-answer counters, trust fill and Spare");
}

/* Phase 16, FIGHT timing: the mint stripe is exactly the perfect
   window (cursor 72..88), the damage curve falls off it, charms add
   on top in every Tide mode, a kill clamps at the keeper's HP, a
   never-pressed marker deals nothing, pause/resume preserves the
   swing, and an off-grid cursor fails battle_ready. */
static void fight_timing(void) {
    static const struct { uint8_t cursor; uint8_t dmg; } curve[] = {
        {72, 13}, {80, 13}, {88, 13}, {92, 11}, {120, 8}, {156, 3}, {160, 3}
    };
    static const uint8_t modes[3] = {0, GENTLE, TEMPEST};
    for (uint8_t m = 0; m < 3; ++m) {
        for (uint8_t i = 0; i < sizeof curve / sizeof curve[0]; ++i) {
            new_game();
            game.settings = (uint8_t)(modes[m] | INSTANT);
            battle_start(CLACK);
            tap(OK); /* FIGHT row -> STRIKE */
            assert(game.scene == STRIKE);
            game.battle.cursor = curve[i].cursor;
            tap(OK);
            assert(game.scene == RESPONSE);
            assert(game.battle.damage == curve[i].dmg);
            assert(game.battle.hp == enemies[CLACK].hp - curve[i].dmg);
            assert(!game.battle.trust); /* every hit breaks trust */
        }
    }
    /* Charm bonuses on the perfect hit in all three Tide modes. */
    for (uint8_t m = 0; m < 3; ++m) {
        for (uint8_t c = NONE; c <= TIDEGLASS; ++c) {
            new_game();
            game.settings = (uint8_t)(modes[m] | INSTANT);
            game.p.charm = (uint8_t)c;
            battle_start(CLACK);
            tap(OK);
            game.battle.cursor = 80;
            tap(OK);
            assert(game.battle.damage ==
                   (uint8_t)(13 + (c == LENS ? 2 : c == TIDEGLASS ? 1 : 0)));
        }
    }
    /* A kill clamps at the keeper's remaining HP and reports BROKEN. */
    new_game();
    game.settings = INSTANT;
    battle_start(CLACK);
    game.battle.hp = 5;
    tap(OK);
    game.battle.cursor = 80;
    tap(OK);
    assert(game.scene == RESPONSE && game.battle.damage == 5 &&
           !game.battle.hp && game.battle.outcome == BROKEN);
    tap(OK);
    assert(game.scene == FIELD && (game.p.cleared & BIT(CLACK)));

    /* Let the marker run off the bar: no press, no damage, no claim. */
    new_game();
    game.settings = INSTANT;
    battle_start(CLACK);
    tap(OK);
    for (int i = 0; i < 45; ++i) step(0);
    assert(game.scene == RESPONSE && !game.battle.damage &&
           game.battle.hp == enemies[CLACK].hp &&
           game.battle.outcome == COUNTER);

    /* Pause mid-swing and come back to the same marker. */
    new_game();
    game.settings = INSTANT;
    battle_start(CLACK);
    tap(OK);
    assert(game.scene == STRIKE);
    tap(CLEAR);
    assert(game.scene == PAUSED && game.resume == STRIKE);
    tap(BACK);
    assert(game.scene == STRIKE && battle_ready(STRIKE));

    /* Off-grid or past-the-end cursors fail closed. */
    new_game();
    battle_start(CLACK);
    soul_begin();
    assert(battle_ready(STRIKE));
    game.battle.cursor = 161;
    assert(!battle_ready(STRIKE));
    game.battle.cursor = 4;
    assert(battle_ready(STRIKE));
    game_init();
    puts("ok: perfect window, damage curve, charms in all modes, clamp, miss, pause");
}

/* Phase 16, ITEM and MERCY edges: refused at full HP, refused when
   empty, one consumption per heal, death restoring the entry stock
   exactly, a retreat keeping the spending and re-snapshotting it,
   and Vesper refusing to let the player leave. */
static void item_mercy_edges(void) {
    new_game();
    game.settings = INSTANT;
    battle_start(CLACK);
    /* Full HP: refused, nothing consumed. */
    while (game.row != 2) tap(DOWN);
    tap(OK);
    assert(game.scene == ITEM);
    tap(OK);
    tap(OK);
    assert(game.scene == COMMAND && game.p.hp == 20 &&
           game.p.stock[BUN] == 2 && game.p.stock[TEA] == 1);
    /* Empty pocket: refused. */
    game.p.stock[BUN] = 0;
    tap(OK);
    tap(OK);
    tap(OK);
    assert(game.scene == COMMAND && !game.p.stock[BUN]);
    /* Partial HP: bread heals nine into the cap, once, then counters. */
    game.p.hp = 12;
    game.p.stock[BUN] = 2;
    tap(OK);
    tap(OK);
    assert(game.scene == RESPONSE && game.p.hp == 20 && game.p.stock[BUN] == 1);
    tap(OK);
    assert(game.scene == DODGE);
    dodge();
    assert(game.scene == COMMAND);

    /* Death restores HP and the stock captured at encounter entry. */
    screen(FALLEN);
    tap(OK);
    assert(game.scene == COMMAND && game.p.hp == max_hp(&game.p) &&
           game.p.stock[BUN] == 2 && game.p.stock[TEA] == 1);

    /* Spend a tea in the fight, then retreat: the spending survives
       and the re-entered encounter snapshots the reduced stock. */
    game.p.hp = 10;
    while (game.row != 2) tap(DOWN);
    tap(OK);                 /* ITEM */
    tap(DOWN); tap(OK);      /* tea row */
    assert(game.scene == RESPONSE && !game.p.stock[TEA]);
    tap(OK);
    assert(game.scene == DODGE);
    dodge();
    assert(game.scene == COMMAND && !game.p.stock[TEA]);
    while (game.row != 3) tap(DOWN);
    tap(OK);
    tap(DOWN); tap(OK);      /* Retreat */
    assert(game.scene == RESPONSE);
    tap(OK);
    assert(game.scene == FIELD && !(game.p.cleared & BIT(CLACK)) &&
           !(game.p.spared & BIT(CLACK)));
    battle_start(CLACK);
    assert(game.battle.entry_stock[BUN] == game.p.stock[BUN] &&
           game.battle.entry_stock[TEA] == game.p.stock[TEA]);

    /* Vesper's tower does not offer Retreat: Back returns to the menu. */
    battle_start(VESPER);
    while (game.row != 3) tap(DOWN);
    tap(OK);
    tap(DOWN); tap(OK);
    assert(game.scene == COMMAND && game.row == 3 &&
           !(game.p.cleared & BIT(VESPER)));
    game_init();
    puts("ok: item refusals, single consumption, death restore, retreat and Vesper Back");
}

/* Phase 16, corrupted battle bytes: every scene-owned index and every
   RESPONSE/STRIKE/DODGE invariant fails closed through battle_ready,
   so a damaged resume reaches the title instead of the renderer. */
static void battle_state_safety(void) {
    new_game();
    battle_start(CLACK);
    soul_begin();
    assert(game.scene == DODGE && battle_ready(DODGE) && battle_ready(COMMAND));
    game.battle.id = KEEPERS;
    assert(!battle_ready(DODGE));
    game.battle.id = CLACK;
    game.battle.command = COMMAND_ROWS;
    assert(!battle_ready(DODGE));
    game.battle.command = 0;
    game.battle.hp = enemies[CLACK].hp + 1;
    assert(!battle_ready(DODGE));
    game.battle.hp = enemies[CLACK].hp;
    game.battle.trust = enemies[CLACK].steps + 1;
    assert(!battle_ready(DODGE));
    game.battle.trust = 0;
    game.battle.turn = ATTACK_CYCLE;
    assert(!battle_ready(DODGE));
    game.battle.turn = 0;
    assert(battle_ready(DODGE));

    /* RESPONSE: a dead keeper reports BROKEN and nothing else. */
    game.scene = RESPONSE;
    game.battle.hp = 0;
    game.battle.outcome = CHOOSE;
    assert(!battle_ready(RESPONSE));
    game.battle.outcome = ESCAPED + 1;
    assert(!battle_ready(RESPONSE));
    game.battle.outcome = SPARED;
    assert(!battle_ready(RESPONSE));
    game.battle.outcome = BROKEN;
    assert(battle_ready(RESPONSE));
    game.battle.hp = enemies[CLACK].hp;
    game.battle.outcome = SPARED;
    assert(battle_ready(RESPONSE));
    game.battle.outcome = ESCAPED + 1;
    assert(!battle_ready(RESPONSE));

    /* STRIKE: the marker must sit on a step inside the bar. */
    game.scene = STRIKE;
    assert(battle_ready(STRIKE));
    game.battle.cursor = 161;
    assert(!battle_ready(STRIKE));
    game.battle.cursor = 2;
    assert(!battle_ready(STRIKE));
    game.battle.cursor = 160;
    assert(battle_ready(STRIKE));

    /* DODGE: limit parity, shot count, soul bounds and the resume
       prefix scan (forced by leaving the DODGE scene). */
    Soul *s = &game.battle.soul;
    game.scene = COMMAND;
    s->limit |= 1;
    assert(!battle_ready(DODGE));
    s->limit &= (uint8_t)~1;
    s->count = SHOT_LIMIT + 1;
    assert(!battle_ready(DODGE));
    s->count = 0;
    s->x = 2;
    assert(!battle_ready(DODGE));
    s->x = ARENA_W / 2;
    s->y = ARENA_H - 2;
    assert(!battle_ready(DODGE));
    s->y = ARENA_H / 2;
    s->tick = s->limit;
    assert(!battle_ready(DODGE));
    s->tick = 0;
    s->count = 1;
    s->shots[0] = (Shot){2, 40, 0, 0};
    assert(!battle_ready(DODGE));
    s->count = 0;
    assert(battle_ready(DODGE));
    game_init();
    puts("ok: corrupted id, rows, HP, trust, turn, outcomes, cursor and dodge state fail closed");
}

/* Phase 16, full attack timelines: exact limits with their trust
   discount, exact volley ticks for each pattern's spawn mask, growth
   only at volleys, and a clean end at the limit with the queue empty. */
static void attack_timeline(void) {
    static const uint8_t want[KEEPERS][ATTACK_CYCLE] = {
        {BREAKERS, BREAKERS, RAINFALL}, {RAINFALL, BREAKERS, RAINFALL},
        {QUILLS, RAINFALL, QUILLS}, {CROSSWIND, DUAL, CROSSWIND},
        {ORBIT, STORM, DUAL}, {STORM, QUILLS, STORM}
    };
    static const uint8_t base[KEEPERS] = {132, 132, 132, 164, 164, 164};
    new_game();
    game.settings = INSTANT;
    for (uint8_t id = 0; id < KEEPERS; ++id) {
        const Enemy *e = &enemies[id];
        for (uint8_t t = 0; t <= e->steps; ++t) {
            battle_start(id);
            game.battle.turn = 0;
            game.battle.trust = t;
            soul_begin();
            Soul *s = &game.battle.soul;
            assert(s->pattern == want[id][t % ATTACK_CYCLE]);
            assert(s->limit == (uint8_t)(base[id] - 12 * t));
            uint8_t mask = (s->pattern == RAINFALL || s->pattern == STORM) ? 15 : 31;
            uint8_t expect = 0;
            for (uint8_t v = 12; (uint8_t)(v + 28) < s->limit; v += mask + 1)
                ++expect;
            uint8_t prev = 0, volleys = 0;
            while (game.scene == DODGE) {
                uint8_t before = s->tick;
                /* The soul holds centre and tanks every hit: this
                   group measures cadence, not survivability (which
                   spawn_fairness and the no-hit routes cover). */
                game.p.hp = max_hp(&game.p);
                step(0);
                if (s->count > prev) {
                    assert(before >= 12 && !((before - 12) & mask) &&
                           (uint8_t)(before + 28) < s->limit);
                    ++volleys;
                }
                prev = s->count;
                assert(s->tick < 200);
            }
            assert(game.scene == COMMAND && volleys == expect);
            assert(s->tick == s->limit && !s->count);
        }
    }
    game_init();
    puts("ok: exact limits, trust discounts, volley ticks and clean attack ends");
}

/* ---- Phase 17: world and story enhancement ---- */

/* The current dialogue page, exactly. Pages never contain a form feed,
   so the authored part and the revealed length must agree. */
static void talk_is(const char *want) {
    assert(game.scene == TALK);
    assert(game.talk.length == strlen(want));
    assert(!strncmp(game.talk.page, want, game.talk.length));
}

/* Drain a no-choice exchange: one OK per authored page. */
static void talk_done(void) {
    while (game.scene == TALK) tap(OK);
}

/* The authoritative objective for the current state: exact text, a
   stable pointer for the map/journal identity contract, and at most
   18 characters so "To do: " + text still ends inside the prompt. */
static void goal(const char *want) {
    const char *g = objective();
    assert(!strcmp(g, want));
    assert(g == objective() && strlen(g) <= 18);
}

static void objective_matrix(void) {
    /* All eight rooms across every meaningful progression state. */
    new_game();
    goal("East to the locks");
    game.p.letter = CARRIED;
    goal("East to the locks");
    game.p.letter = DELIVERED;
    game.p.cleared = game.p.spared = ALL_KEEPERS;
    goal("East to the locks");

    game.p = (Player){0}; game.p.room = LOCKS;
    goal("Meet Clack");
    game.p.cleared = BIT(CLACK);
    goal("East to Lamplow");
    game.p.spared = BIT(CLACK);
    goal("East to Lamplow");

    game.p = (Player){0}; game.p.room = QUAY;
    goal("South: Bellwood");
    game.p.letter = CARRIED;
    goal("Deliver the letter"); /* the hand-in wins while Fen is here */
    game.p.letter = UNSENT;
    game.p.cleared = BIT(NIB);
    goal("South: Bellwood");
    game.p.cleared = BIT(BRIAR);
    goal("East: Ink Grotto");
    game.p.cleared = BRANCHES;
    goal("North: Wind Stair");
    game.p.letter = CARRIED;
    goal("Deliver the letter");
    game.p.letter = DELIVERED;
    goal("North: Wind Stair");

    game.p = (Player){0}; game.p.room = WOOD;
    goal("Read the sign");
    game.p.tune = 1; goal("Ring Bud");
    game.p.tune = 2; goal("Ring Flower");
    game.p.tune = 3; goal("Wake Briar");
    game.p.cleared = BIT(BRIAR); goal("North to town");
    game.p.spared = BIT(BRIAR);  goal("North to town");

    game.p = (Player){0}; game.p.room = GROTTO;
    goal("Find Nib");
    game.p.cleared = BIT(NIB); goal("West to town");

    game.p = (Player){0}; game.p.room = STAIR;
    goal("Meet Gale");
    game.p.cleared = BIT(GALE); goal("Climb north");

    game.p = (Player){0}; game.p.room = CROWN;
    goal("Face Vesper");
    game.p.cleared = BIT(VESPER); goal("Touch the Bell");
    game.p.progress = SHOAL_RESONANCE; /* the song never redirects the bell */
    goal("Touch the Bell");

    game.p = (Player){0}; game.p.room = SHOAL;
    goal("Meet Morrow");
    game.p.cleared = BIT(MORROW); goal("West to Bell Crown");
    game.p.spared = BIT(MORROW);
    game.p.progress = (uint8_t)(CACHE_ROOMS | MEMORY_FLAGS | SHOAL_RESONANCE);
    goal("West to Bell Crown");

    game_init();
    puts("ok: eight room objectives across keeper, letter, chime and optional states");
}

static void context_boards(void) {
    static const char *const dodge_page =
        "In a squall, move your gold soul\nbetween the red sparks.\nYou only need to outlast them.";
    game_init(); new_game(); game.settings = INSTANT;

    /* Wreck Beach: the controls sign is evergreen. */
    game.p.room = BEACH;
    interact(BOARD);
    talk_is("Arrows to walk. 2nd to talk.\nCLEAR opens your pack and save.\nFind the east arrow to leave.");
    talk_done();

    /* Salt Locks: tutorial before, toll paid after; dodge page verbatim. */
    game.p.room = LOCKS;
    interact(BOARD);
    talk_is("Try ACT and read the keeper.\nWhen all pips glow, try MERCY.");
    tap(OK); talk_is(dodge_page); talk_done();
    game.p.cleared = BIT(CLACK);
    interact(BOARD);
    talk_is("East gate stands open.");
    talk_done();

    /* Lamplow: four states of the gate note. */
    game.p.room = QUAY; game.p.cleared = 0;
    interact(BOARD);
    talk_is("Two notes lift the north gate.\nEast: Nib in Ink Grotto.\nSouth: Briar in Bellwood.");
    talk_done();
    game.p.cleared = BIT(BRIAR);
    interact(BOARD);
    talk_is("One note still rings.");
    talk_done();
    game.p.cleared = BIT(NIB);
    interact(BOARD);
    talk_is("One note still rings.");
    talk_done();
    game.p.cleared = BRANCHES;
    interact(BOARD);
    talk_is("North gate is open.");
    talk_done();

    /* Bellwood: puzzle, then sung, then resolved. */
    game.p.room = WOOD; game.p.cleared = 0; game.p.tune = 0;
    interact(BOARD);
    talk_is("To wake a tree, ring in order:\nRain, then Bud, then Flower.\nLook for R, B and F.");
    talk_done();
    game.p.tune = 3;
    interact(BOARD);
    talk_is("All three notes sung.");
    talk_done();

    /* Ink Grotto: the clue, then the looted chest. */
    game.p.room = GROTTO; game.p.cleared = 0; game.p.tune = 0; game.p.progress = 0;
    interact(BOARD);
    talk_is("The lens in the north chest\nmakes a lamp burn hotter.\nChange charms in the pause menu.");
    talk_done();
    game.p.progress = BIT(GROTTO);
    interact(BOARD);
    talk_is("Chest stands open.");
    talk_done();

    /* Wind Stair: the carving, then the watch ended. */
    game.p.room = STAIR; game.p.progress = 0;
    interact(BOARD);
    talk_is("A sailor carved these words:\n'Gale still waits on this stair.\nNobody told her the war is over.'");
    talk_done();
    game.p.cleared = BIT(GALE);
    interact(BOARD);
    talk_is("Gale's watch ends.");
    talk_done();

    /* Bell Crown has no sign, in every state. */
    game.p.room = CROWN; game.p.cleared = 0;
    interact(BOARD);
    talk_is("Nothing to read here.");
    talk_done();
    game.p.cleared = BIT(VESPER);
    interact(BOARD);
    talk_is("Nothing to read here.");
    talk_done();

    /* Glass Shoal: the clue is byte-identical before and after the song. */
    game.p.room = SHOAL; game.p.cleared = 0; game.p.progress = 0;
    interact(BOARD);
    talk_is("The pools hold what the tide\nforgot. Morrow keeps them.\nTwo pools and one pale shore.");
    tap(OK);
    talk_is("Keel first. Then Lantern.\nDawn is last. Wear Tideglass\nand let every Echo answer.");
    talk_done();
    game.p.progress = SHOAL_RESONANCE;
    interact(BOARD);
    talk_is("The pools hold what the tide\nforgot. Morrow keeps them.\nTwo pools and one pale shore.");
    tap(OK);
    talk_is("Keel first. Then Lantern.\nDawn is last. Wear Tideglass\nand let every Echo answer.");
    talk_done();

    /* Reading a sign never moves a byte — twice. */
    Player before = game.p;
    interact(BOARD); talk_done();
    interact(BOARD); talk_done();
    assert(!memcmp(&before, &game.p, sizeof before));

    game_init();
    puts("ok: context-aware signs in every state, fresh texts preserved, Crown hole intact");
}

static void keeper_followups(void) {
    static const uint8_t kroom[KEEPERS] = {LOCKS, WOOD, GROTTO, STAIR, CROWN, SHOAL};
    static const char *const after_more[KEEPERS] = {
        "Four locks counted.",
        "Three voices hum.",
        "You carried dawn.",
        "Mail boat went.",
        "Keel's light rides.",
        "Pools sing back."
    };
    static const char *const stones[KEEPERS] = {
        "Clack still counts.",
        "Bell is silent.",
        "Ink is dry.",
        "Watch is over.",
        "Stars are out.",
        "Glass bird sleeps."
    };
    game_init(); new_game(); game.settings = INSTANT;
    for (uint8_t id = 0; id < KEEPERS; ++id) {
        /* Spared with the milestone: the established line, then the
           contextual page, then silence. */
        new_game();
        game.p.room = kroom[id];
        game.p.cleared = game.p.spared = (uint8_t)BIT(id);
        switch (id) {
        case CLACK:  game.p.progress = CACHE_ROOMS; break;
        case BRIAR:  game.p.progress = MEMORY_FLAGS; break;
        case NIB:    game.p.progress = MEMORY_DAWN; break;
        case GALE:   game.p.letter = DELIVERED; break;
        case VESPER: game.p.progress = MEMORY_KEEL; break;
        default:     game.p.progress = SHOAL_RESONANCE; break;
        }
        interact(KEEPER);
        assert(game.talk.speaker == keeper_names[id]);
        talk_is(enemies[id].after);
        assert(game.talk.more && !strcmp(game.talk.more, after_more[id]));
        tap(OK);
        talk_is(after_more[id]);
        assert(!game.talk.more);
        talk_done();

        /* Spared without the milestone: only page one. */
        new_game();
        game.p.room = kroom[id];
        game.p.cleared = game.p.spared = (uint8_t)BIT(id);
        interact(KEEPER);
        talk_is(enemies[id].after);
        assert(!game.talk.more);
        tap(OK);
        assert(game.scene == FIELD);

        /* Defeated: a stone of its own, never a reconciliation and
           never the spared line. */
        new_game();
        game.p.room = kroom[id];
        game.p.cleared = (uint8_t)BIT(id);
        interact(KEEPER);
        talk_is(stones[id]);
        assert(strcmp(stones[id], enemies[id].after) != 0);
        tap(OK);
        assert(game.scene == FIELD);

        /* Re-reading the stone and the spare never moves a byte. */
        Player before = game.p;
        interact(KEEPER); tap(OK); assert(game.scene == FIELD);
        interact(KEEPER); tap(OK); assert(game.scene == FIELD);
        assert(!memcmp(&before, &game.p, sizeof before));
    }
    game_init();
    puts("ok: six spared follow-ups, six distinct stones and read-only keeper rereads");
}

static void pip_fen_reactions(void) {
    game_init(); new_game(); game.settings = INSTANT;

    /* Pip: the offer and its accepted reply keep their exact pages. */
    game.p.room = BEACH;
    interact(PIP);
    assert(game.talk.choice == LETTER);
    talk_is("Your lamp is dry on the inside!\nTake my letter to Fen in town?\nMy wings won't do another trip.");
    assert(!game.talk.more);
    tap(OK); /* Take it */
    assert(game.p.letter == CARRIED);
    talk_is("Careful of the ink.\nIt's blackberry.");
    tap(OK);
    assert(game.scene == FIELD);
    interact(PIP);
    talk_is("Fen wears a green cap.\nIt used to be my whole tent.");
    tap(OK);
    assert(game.scene == FIELD);

    /* Delivered: the reply and nothing else. */
    game.p.letter = DELIVERED;
    interact(PIP);
    talk_is("A reply! In a bottle!\nIt's a drawing of two tents.");
    assert(!game.talk.more);
    tap(OK);
    assert(game.scene == FIELD);
    Player pip_before = game.p;
    interact(PIP); talk_done();
    assert(!memcmp(&pip_before, &game.p, sizeof pip_before));

    /* Fen: the waiting text, then the delivery with its exact reward. */
    new_game();
    game.p.room = QUAY;
    interact(FEN);
    talk_is("I've written to every ship.\nNobody's seen my little Pip.\nDid you check the beach?");
    tap(OK);
    assert(game.scene == FIELD);
    game.p.letter = CARRIED;
    interact(FEN);
    talk_is("'Dear Dad, I made it ashore.'\nThat's all it says.\nThat's all I needed.");
    assert(game.p.letter == DELIVERED && game.p.charm == SHELL);
    assert(!game.talk.more); /* no Lantern memory yet */
    tap(OK);
    talk_is("Take my Shell charm.\nIt takes one sting out of a hit.\nHere. I've tied it on.");
    tap(OK);
    assert(game.scene == FIELD);
    interact(FEN);
    talk_is("Do you think a moth would like\na house with a lighthouse view?");
    assert(!game.talk.more);
    tap(OK);
    assert(game.scene == FIELD);
    game.p.progress = MEMORY_LANTERN;
    interact(FEN);
    talk_is("Do you think a moth would like\na house with a lighthouse view?");
    assert(game.talk.more && !strcmp(game.talk.more,
                                      "The harbour lamp burns."));
    tap(OK);
    talk_is("The harbour lamp burns.");
    tap(OK);
    assert(game.scene == FIELD);
    Player fen_before = game.p;
    interact(FEN); talk_done();
    assert(!memcmp(&fen_before, &game.p, sizeof fen_before));

    /* The delivery itself gains the page when the Lantern came first. */
    new_game();
    game.p.room = QUAY;
    game.p.letter = CARRIED;
    game.p.progress = MEMORY_LANTERN;
    interact(FEN);
    assert(game.p.letter == DELIVERED && game.p.charm == SHELL);
    talk_is("'Dear Dad, I made it ashore.'\nThat's all it says.\nThat's all I needed.");
    tap(OK);
    talk_is("Take my Shell charm.\nIt takes one sting out of a hit.\nHere. I've tied it on.");
    assert(game.talk.more);
    tap(OK);
    talk_is("The harbour lamp burns.");
    tap(OK);
    assert(game.scene == FIELD);

    game_init();
    puts("ok: Pip and Fen letter pages, milestone reactions and unchanged rewards");
}

static void lamp_discoveries(void) {
    game_init(); new_game(); game.settings = INSTANT;

    /* Three caches: the reward alone. */
    game.p.room = BEACH;
    interact(CACHE);
    talk_is("Two brine buns!\nThe little salt curls are intact.");
    assert(!game.talk.more);
    tap(OK);
    assert(game.scene == FIELD && game.p.stock[BUN] == 4);

    /* The fourth cache: the reward, then the count. */
    game.p.room = STAIR;
    game.p.progress = (uint8_t)(CACHE_ROOMS & ~BIT(STAIR));
    interact(CACHE);
    talk_is("You stow a flask of glow tea.\nA tiny sun swims inside.");
    assert(!game.talk.more);
    tap(OK);
    assert(game.scene == FIELD && journal_cache_count(&game.p) == 4);
    Player before = game.p;
    interact(CACHE);
    talk_is("Only crumbs and salt.");
    assert(!game.talk.more);
    tap(OK);
    assert(!memcmp(&before, &game.p, sizeof before));

    /* Two Echoes: the fragment alone; the third completes the count. */
    new_game();
    game.p.room = QUAY;
    game.p.progress = MEMORY_KEEL;
    interact(MEMORY);
    talk_is("The harbor lamp remembers\nthe night it burned for a boat\nthat never came back.");
    assert(!game.talk.more);
    tap(OK);
    game.p.room = GROTTO;
    game.p.progress = (uint8_t)(MEMORY_KEEL | MEMORY_LANTERN);
    interact(MEMORY);
    talk_is("Ink pools hold the morning.\nThe dawn you never saw\nis still down here, waiting.");
    assert(!game.talk.more);
    tap(OK);
    assert(game.scene == FIELD && journal_memory_count(&game.p) == 3);
    before = game.p;
    interact(MEMORY);
    talk_is("The echo is part of you now.");
    assert(!game.talk.more);
    tap(OK);
    assert(!memcmp(&before, &game.p, sizeof before));

    game_init();
    puts("ok: fourth-cache and third-Echo lamp pages with repeat reads inert");
}

static void dialogue_flow(void) {
    game_init(); new_game(); game.settings = 0; /* typewriter */

    /* A one-page sign reveals exactly like any authored page. */
    game.p.room = LOCKS;
    game.p.cleared = BIT(CLACK);
    interact(BOARD);
    assert(game.talk.shown == 0);
    while (game.talk.shown < game.talk.length) tap(0);
    tap(OK);
    assert(game.scene == FIELD);

    /* A two-page script steps page by page, then closes. */
    game.p.letter = CARRIED;
    interact(FEN);
    assert(game.talk.shown == 0);
    while (game.talk.shown < game.talk.length) tap(0);
    tap(OK);
    /* tap()'s keyless half steps the typewriter two glyphs forward. */
    talk_is("Take my Shell charm.\nIt takes one sting out of a hit.\nHere. I've tied it on.");
    assert(game.talk.shown <= 2);
    while (game.talk.shown < game.talk.length) tap(0);
    tap(OK);
    assert(game.scene == FIELD);

    /* The conditional page: reveal, pop once, then gone for good. */
    game.p.cleared = game.p.spared = BIT(CLACK);
    game.p.progress = CACHE_ROOMS;
    interact(KEEPER);
    assert(game.talk.more && game.talk.shown == 0);
    while (game.talk.shown < game.talk.length) tap(0);
    tap(OK);
    talk_is("Four locks counted.");
    assert(!game.talk.more && game.talk.shown <= 2);
    while (game.talk.shown < game.talk.length) tap(0);
    tap(OK);
    assert(game.scene == FIELD);

    /* A fresh exchange never inherits the follow-up. */
    interact(BOARD);
    assert(!game.talk.more);
    talk_done();

    /* Pause and resume in the middle of a contextual page. */
    interact(KEEPER);
    assert(game.talk.more);
    tap(CLEAR);
    assert(game.scene == PAUSED && game.resume == TALK);
    tap(BACK);
    assert(game.scene == TALK && game.talk.more);
    talk_done();
    assert(game.scene == FIELD);

    /* INSTANT reveals the whole exchange in one press per page. */
    game.settings = INSTANT;
    interact(KEEPER);
    assert(game.talk.shown == game.talk.length);
    tap(OK);
    assert(game.scene == TALK && !game.talk.more);
    talk_is("Four locks counted.");
    tap(OK);
    assert(game.scene == FIELD);

    game_init();
    puts("ok: follow-up page mechanics, typewriter reveal, pause and resume mid-text");
}

static void story_readonly(void) {
    /* Every Phase 17 read path twice: after the documented first
       grant, no interaction may move a single Player byte. */
    game_init(); new_game(); game.settings = INSTANT;
    static const uint8_t kroom[KEEPERS] = {LOCKS, WOOD, GROTTO, STAIR, CROWN, SHOAL};
    static const uint8_t all_rooms[ROOM_COUNT] = {
        BEACH, LOCKS, QUAY, WOOD, GROTTO, STAIR, CROWN, SHOAL
    };

    /* Signs in every rich state. */
    for (uint8_t i = 0; i < ROOM_COUNT; ++i) {
        new_game();
        game.p.room = all_rooms[i];
        game.p.tune = 3;
        game.p.cleared = game.p.spared = ALL_KEEPERS;
        game.p.letter = DELIVERED;
        game.p.progress = (uint8_t)(CACHE_ROOMS | MEMORY_FLAGS | SHOAL_RESONANCE);
        Player before = game.p;
        interact(BOARD); talk_done();
        interact(BOARD); talk_done();
        assert(!memcmp(&before, &game.p, sizeof before));
    }

    /* Keepers: spared with full context, and defeated. */
    for (uint8_t id = 0; id < KEEPERS; ++id) {
        new_game();
        game.p.room = kroom[id];
        game.p.cleared = game.p.spared = (uint8_t)BIT(id);
        game.p.progress = (uint8_t)(CACHE_ROOMS | MEMORY_FLAGS | SHOAL_RESONANCE);
        game.p.letter = DELIVERED;
        Player before = game.p;
        interact(KEEPER); talk_done();
        interact(KEEPER); talk_done();
        assert(!memcmp(&before, &game.p, sizeof before));
        game.p.spared = 0;
        before = game.p;
        interact(KEEPER); talk_done();
        interact(KEEPER); talk_done();
        assert(!memcmp(&before, &game.p, sizeof before));
    }

    /* Pip: the accept is the one-time grant, then every reread is inert. */
    new_game();
    interact(PIP);
    assert(game.talk.choice == LETTER);
    tap(OK);
    assert(game.p.letter == CARRIED);
    Player after = game.p;
    interact(PIP); talk_done();
    assert(!memcmp(&after, &game.p, sizeof after));
    new_game();
    game.p.letter = DELIVERED;
    game.p.progress = MEMORY_KEEL;
    after = game.p;
    interact(PIP); talk_done();
    interact(PIP); talk_done();
    assert(!memcmp(&after, &game.p, sizeof after));

    /* Fen: refusal is inert, delivery is the one-time grant. */
    new_game();
    after = game.p;
    interact(FEN); talk_done();
    interact(FEN); talk_done();
    assert(!memcmp(&after, &game.p, sizeof after));
    game.p.letter = CARRIED;
    interact(FEN); talk_done();
    assert(game.p.letter == DELIVERED && game.p.charm == SHELL);
    after = game.p;
    interact(FEN); talk_done();
    interact(FEN); talk_done();
    assert(!memcmp(&after, &game.p, sizeof after));

    /* Chest and fragment: first grant, then inert. */
    new_game();
    game.p.room = GROTTO;
    interact(CACHE); talk_done();
    after = game.p;
    interact(CACHE); talk_done();
    interact(CACHE); talk_done();
    assert(!memcmp(&after, &game.p, sizeof after));
    new_game();
    game.p.room = BEACH;
    interact(MEMORY); talk_done();
    after = game.p;
    interact(MEMORY); talk_done();
    interact(MEMORY); talk_done();
    assert(!memcmp(&after, &game.p, sizeof after));

    /* Chimes: one correct step grants, a completed set never moves. */
    new_game();
    game.p.room = WOOD;
    interact(RAIN); talk_done();
    assert(game.p.tune == 1);
    game.p.tune = 3;
    after = game.p;
    interact(FLOWER); talk_done();
    interact(FLOWER); talk_done();
    assert(!memcmp(&after, &game.p, sizeof after));

    game_init();
    puts("ok: every new story read path is read-only on the second pass");
}

int main(void) {
    harness_selftest();
    checkpoint_serial_matrix();
    checkpoint_torn_writes();
    archive_torn_writes();
    slot_failure_matrix();
    archive_serial_matrix();
    player_validation_sweep();
    restart_recovery();
    api_contract();
    checkpoint_archive_independence();
    storage_status_ui();
    test_save();
    test_archive();
    test_progress();
    test_fifth();
    test_charm_save();
    test_daybreak();
    tidelight_archive();
    test_engine();
    gallery_test();
    journal_test();
    echoes_test();
    menus();
    text_limits();
    geometry();
    movement();
    atlas();
    shoal_world();
    patterns();
    battle_cases();
    morrow_battle();
    equipment();
    play(STORY_KEEPERS, true, false, false, CHORUS);
    play(0, false, false, false, SILENCE);
    play(BIT(NIB), false, false, false, ECHO);
    play(BIT(GALE) | BIT(CLACK), true, true, false, WATCH);
    /* The sixth ending, reached through a real peaceful playthrough:
       letter delivered, chimes at three, all four caches, all three
       fragments and every story keeper spared. */
    play(STORY_KEEPERS, true, false, true, DAYBREAK);
    tap(CLEAR);
    assert(game.scene == EXIT);
    puts("ok: six complete routes, all encounters and endings, checkpoint/continue, restart");
    daybreak_route();
    daybreak_rules();
    tide_options();
    tempest_rules();
    patterns_by_mode();
    difficulty_routes();
    shoal_save();
    resonance_save();
    story_ending_compat();
    resonance_rules();
    resonance_sequence();
    resonance_reward();
    resonance_state();
    tidelight_rules();
    tidelight_route();
    tidelight_final_choice();
    tidelight_combinations();
    locked_door_messages();
    invalid_input_safety();
    spawn_fairness();
    trust_rotation();
    keeper_acts();
    fight_timing();
    item_mercy_edges();
    battle_state_safety();
    attack_timeline();
    objective_matrix();
    context_boards();
    keeper_followups();
    pip_fen_reactions();
    lamp_discoveries();
    dialogue_flow();
    story_readonly();
    charm_unlocks();
    charm_cycle();
    charm_combat();
    charm_difficulty();
}
