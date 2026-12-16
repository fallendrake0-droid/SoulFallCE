#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <time.h>
#include <keypadc.h>
#include "art.h"
#include "engine.h"
#include "game.h"
#include "render.h"
#include "save.h"

static uint32_t now, increment, torn;
static unsigned reads;

clock_t test_clock(void) {
    ++reads;
    if (torn) {
        uint32_t bad = torn;
        torn = 0;
        return bad;
    }
    uint32_t sample = now;
    now += increment;
    return sample;
}

static void timing(void) {
    Timing t = {0};
    assert(!timing_init(&t, 0) && !timing_init(&t, 19));
    assert(!timing_init(&t, 31) && !timing_init(&t, UINT_MAX));
    /* A zero budget must not turn a failed init into an unpaced loop. */
    assert(!timing_finish(&t));
    t.fps = 30;
    assert(!timing_finish(&t) && !reads);
    t.interval = 1092;
    t.fps = MAX_FPS + 1;
    assert(!timing_finish(&t) && !reads);
    /* A split little-endian read during ffffffff -> 0 can have a zero
       high byte and stale low bytes. It must not end the frame early. */
    now = UINT32_MAX - 511;
    assert(timing_init(&t, 30));
    now = 0;
    increment = 1;
    torn = 0x00ffffff;
    assert(timing_finish(&t) && t.delta == 1092 && t.last == 580);
    for (unsigned rate = 20; rate <= 30; ++rate) {
        uint32_t start = UINT32_MAX - 600;
        now = start;
        assert(timing_init(&t, rate));
        assert(t.last == start && !t.frames && !t.elapsed && !t.delta && !t.carry);
        assert(t.interval == 32768 / rate && t.fps == rate);
        /* One tick early, then exactly due. Cross 0 in the first frame. */
        increment = 1;
        for (unsigned i = 1; i <= rate; ++i) {
            uint32_t deadline = i * 32768 / rate;
            now = start + deadline - 1;
            reads = 0;
            uint32_t prev = t.elapsed;
            assert(timing_finish(&t) && reads == (i == 1 ? 3u : 2u));
            assert(t.last == start + deadline && t.frames == i);
            assert(t.delta == deadline - prev && t.elapsed == deadline);
        }
        assert(t.elapsed == 32768 && !t.carry);
    }
    /* An overrun must not make the next update free. */
    now = t.last + 100000;
    reads = 0;
    assert(timing_finish(&t) && reads == 1 && t.delta == 100000);
    now = t.last + t.interval - 1;
    reads = 0;
    assert(timing_finish(&t) && reads == 2 && t.delta == t.interval);
    t.frames = UINT_MAX;
    t.elapsed = UINT32_MAX;
    now = t.last + 2000;
    assert(timing_finish(&t) && !t.frames && t.elapsed == 1999);
    increment = 0;
    reads = 0;
    assert(!timing_finish(&t) && reads > 0 && reads <= 16384);
    assert(!t.frames && t.elapsed == 1999 && t.delta == 2000);
    puts("ok: fractional pacing 20-30 Hz, bad rates, rollover, overruns, stopped timer");
}

/* The real engine loop calls the rendering hooks and kb_Scan. Pack both
   banks together only for the test vectors; check the order and masks. */
enum { MODE = 256, MASKS = 512 };
typedef struct { uint16_t held; uint8_t scene, row, redraw; } Step;
static const Step script[] = {
    {ENTER | CLEAR | MODE | UP, TITLE, 0, FULL},
    {ENTER | CLEAR | MODE | UP, TITLE, 0, STILL},
    {0, TITLE, 0, STILL},
    {UP | MODE, TITLE, GALLERY_ROW, MOTION},
    /* UP is still held from the wrap: LEFT is the fresh row-up press. */
    {LEFT | MODE, TITLE, TEST_ROW, MOTION},
    {UP | MODE | SECOND, TEST, 0, FULL},
    {SECOND | ENTER, TEST, 0, MOTION},
    {ENTER, TEST, 0, MOTION},
    {MODE, PAUSED, 0, MOTION},
    {MODE, PAUSED, 0, STILL},
    {0, PAUSED, 0, STILL},
    {UP | LEFT, PAUSED, 0, MOTION},
    {UP | LEFT, PAUSED, 0, STILL},
    {0, PAUSED, 0, MOTION},
    {MODE, TEST, 0, MOTION},
    {MODE, TEST, 0, MOTION},
    {0, TEST, 0, MOTION},
    {MODE | SECOND, PAUSED, 0, MOTION},
    {BACK, TITLE, TEST_ROW, FULL},
    {BACK, TITLE, TEST_ROW, STILL},
    {ENTER, TEST, 0, FULL},
    {MODE, PAUSED, 0, MOTION},
    {0, PAUSED, 0, STILL},
    {CLEAR | BACK | MODE, EXIT, 0, STILL}
};
static unsigned begins, ends, scans, draws;
static bool scripted, inject_fault;
uint8_t kb_Data[8];

static void expect_state(unsigned index) {
    if (game.scene != script[index].scene || game.row != script[index].row)
        fprintf(stderr, "script[%u]: got scene=%u row=%u want scene=%u row=%u\n",
                index, game.scene, game.row, script[index].scene, script[index].row);
    assert(game.scene == script[index].scene && game.row == script[index].row);
    assert(game.redraw == script[index].redraw);
}

static void set_keys(unsigned held) {
    /* Include unrelated keys and unused group bits in every scan. */
    kb_Data[1] = 0x1f | (held & SECOND ? 0x20 : 0) | (held & MODE ? 0x40 : 0)
                      | (held & BACK ? 0x80 : 0);
    kb_Data[6] = 0xbe | (held & ENTER ? 0x01 : 0) | (held & CLEAR ? 0x40 : 0);
    kb_Data[7] = 0xf0 | (held & 15);
}

void kb_Scan(void) {
    if (scripted) {
        assert(begins == ends + 1 && scans < sizeof script / sizeof script[0]);
        assert(reads == scans + 1);
        if (scans) expect_state(scans - 1);
        set_keys(script[scans].held);
        if (inject_fault && scans == 1) game.row = TITLE_ROWS;
    }
    ++scans;
}

static void expect_keys(const Input *input, unsigned held, unsigned before) {
    const KeyState *play = &input->play, *aux = &input->aux;
    assert(play->held == (uint8_t)held);
    assert(input_pressed(play) == (uint8_t)(held & ~before));
    assert(input_released(play) == (uint8_t)(before & ~held));
    assert(aux->held == (held & MODE ? AUX_MODE : 0));
    assert(input_pressed(aux) == ((held & ~before) & MODE ? AUX_MODE : 0));
    assert(input_released(aux) == ((before & ~held) & MODE ? AUX_MODE : 0));
}

void render_init(void) {
    assert(begins == ends && game.scene == BOOT);
    ++begins;
}

void render(const Input *input, const Timing *timer) {
    assert(scans && begins == ends + 1 && reads == scans);
    unsigned i = scans - 1;
    expect_state(i);
    assert(game.redraw != STILL && game.scene != EXIT && timer->frames == i);
    expect_keys(input, script[i].held, i ? script[i - 1].held : script[i].held);
    ++draws;
}

void render_shutdown(void) {
    assert(game.scene == EXIT && begins == ends + 1);
    ++ends;
}

static void inputs(void) {
    assert(OK == (ENTER | SECOND) && sizeof(Input) == 4);
    for (unsigned i = 0; i < MASKS; ++i) {
        Input first = {0};
        set_keys(i);
        input_scan(&first);
        expect_keys(&first, i, 0);
        for (unsigned j = 0; j < MASKS; ++j) {
            Input next = first;
            set_keys(j);
            input_scan(&next);
            expect_keys(&next, j, i);
            input_scan(&next);
            expect_keys(&next, j, j);
        }
    }
    assert(scans == MASKS * (1 + 2 * MASKS));
    puts("ok: all 512 mapped key masks and 262,144 press/hold/release transitions");
}

static void states(void) {
    Input confirm = {0};
    input_update(&confirm.play, SECOND);
    game_init();
    assert(game_step(&confirm));
    assert(game.scene == TITLE && !game.row);
    game.notice = "test";
    game.row = TEST_ROW;
    assert(game_step(&confirm));
    assert(game.scene == TEST && !game.notice && !game.row);
    screen(UINT8_MAX);
    assert(game.scene == EXIT && game.redraw == STILL);
    assert(game_step(&confirm));
    assert(game.scene == EXIT);
    game.scene = UINT8_MAX;
    game.battle.id = UINT8_MAX; /* Must never dispatch to the battle code. */
    assert(!game_step(&confirm));
    assert(game.scene == EXIT);
    game_init();
    screen(PAUSED);
    game.resume = TITLE;
    assert(!game_step(&confirm));
    assert(game.scene == EXIT);
    game_init();
    new_game();
    battle_start(CLACK);
    screen(PAUSED);
    game.resume = ITEM;
    game.resume_row = UINT8_MAX;
    assert(!game_step(&confirm));
    assert(game.scene == EXIT); /* Invalid cursor must not reach stock[]. */
    game_init();
    new_game();
    screen(LEAVE);
    game.resume = FIELD;
    game.row = 1;
    input_update(&confirm.play, 0);
    input_update(&confirm.play, CLEAR | SECOND);
    assert(game_step(&confirm));
    assert(game.scene == PAUSED); /* Cancel wins even on Go to title. */
    /* Resume a real second choice, not just row zero. */
    game.settings = INSTANT;
    interact(PIP);
    input_update(&confirm.play, DOWN);
    assert(game_step(&confirm) && game.scene == TALK && game.row == 1);
    input_update(&confirm.play, CLEAR);
    assert(game_step(&confirm) && game.scene == PAUSED && game.resume_row == 1);
    input_update(&confirm.play, BACK);
    assert(game_step(&confirm) && game.scene == TALK && game.row == 1);
    puts("ok: boot, title, test, transient cleanup, invalid scenes and resume, terminal exit");
}

static void expect_fault(uint8_t scene, uint8_t row) {
    Input confirm = {0};
    input_update(&confirm.play, ENTER);
    screen(scene);
    game.row = row;
    assert(!game_step(&confirm));
    assert(game.scene == EXIT && game.redraw == STILL && !game.notice);
}

static void invalid_states(void) {
    /* A damaged cursor must not spend an item, overwrite a checkpoint,
       or select the destructive fallback in the leave menu. */
    static const struct { uint8_t scene, row; } bad[] = {
        {TITLE, TITLE_ROWS}, {OPTIONS, 3}, {PAUSED, 6}, {PACK, ITEMS},
        {LEAVE, 2}, {COMMAND, 4}, {ACT, 2}, {ITEM, UINT8_MAX},
        {MERCY, 2}, {FALLEN, 2}, {TEST, 1}, {FIELD, 1}
    };
    game_init();
    new_game();
    battle_start(CLACK); /* Valid encounter data so the bad row is the only fault. */
    game.resume = FIELD;
    for (unsigned i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        expect_fault(bad[i].scene, bad[i].row);
    assert(save_load(NULL) == MISSING);
    game.resume = TEST;
    expect_fault(PACK, 0);
    expect_fault(LEAVE, 0);
    expect_fault(PAUSED, 1);
    game.resume_row = 1;
    expect_fault(PAUSED, 0);
    puts("ok: invalid cursors, pause menus and test resume targets rejected");
}

static void invalid_payloads(void) {
    /* Even a valid resume ID and cursor need an initialised scene. */
    game_init();
    game.resume = FIELD;
    expect_fault(PAUSED, 0);
    new_game();
    /* 3 is Tideglass (Phase 10) and now valid; the first out-of-range
       charm value must still fail closed. */
    game.p.charm = CHARM_COUNT;
    expect_fault(PAUSED, 0);
    new_game();
    game.resume = TALK;
    expect_fault(PAUSED, 0);
    introduction();
    game.resume_row = 1; /* Plain text has no choices. */
    expect_fault(PAUSED, 0);
    game.resume_row = 0;
    game.p.room = ROOM_COUNT;
    expect_fault(PAUSED, 0);
    game.p.room = BEACH;
    game.talk.shown = game.talk.length + 1;
    expect_fault(PAUSED, 0);

    game_init();
    new_game();
    game.resume = COMMAND;
    expect_fault(PAUSED, 0); /* Empty union, not the first enemy. */
    game.walking_patch[0] = PATCH_W;
    game.resume = ACT;
    expect_fault(PAUSED, 0);
    battle_start(CLACK);
    game.resume = RESPONSE;
    expect_fault(PAUSED, 0); /* No text page. */
    game.settings = INSTANT;
    begin_text("Test");
    game.battle.outcome = COUNTER;
    game.battle.turn = ATTACK_CYCLE;
    expect_fault(RESPONSE, 0);
    game.battle.turn = 0;
    game.battle.outcome = BROKEN; /* Defeat with HP remaining. */
    expect_fault(RESPONSE, 0);
    game.battle.outcome = UINT8_MAX;
    expect_fault(RESPONSE, 0);
    battle_start(CLACK);
    game.battle.hp = UINT8_MAX;
    expect_fault(COMMAND, 0);
    battle_start(CLACK);
    game.battle.trust = UINT8_MAX;
    expect_fault(ACT, 0);
    expect_fault(MERCY, 0);
    battle_start(CLACK);
    game.battle.command = COMMAND_ROWS;
    game.resume = ITEM;
    expect_fault(PAUSED, 0);
    battle_start(CLACK);
    game.battle.cursor = UINT8_MAX;
    game.resume = STRIKE;
    expect_fault(PAUSED, 0);
    soul_begin();
    game.battle.soul.count = SHOT_LIMIT + 1;
    expect_fault(DODGE, 0);
    game.battle.soul.count = 0;
    game.battle.soul.pattern = PATTERNS;
    game.resume = DODGE;
    expect_fault(PAUSED, 0);
    puts("ok: empty and inconsistent field, dialogue and encounter data rejected");
}

static void unsafe_draws(void) {
    /* These scenes would draw immediately on resume, before the usual
       movement and shot removal pass can restore the coordinate bounds. */
    game_init();
    new_game();
    game.resume = FIELD;
    game.p.y = 206;
    expect_fault(PAUSED, 0);
    new_game();
    game.p.x = 0;
    expect_fault(FIELD, 0);
    new_game();
    game.p.hp = UINT8_MAX;
    expect_fault(PACK, 0);
    new_game();
    introduction();
    game.resume = TALK;
    game.talk.face = ART_COUNT;
    expect_fault(PAUSED, 0);
    game.talk.face = FIR; /* 1x tile, not a 2x face */
    expect_fault(TALK, 0);
    battle_start(CLACK);
    soul_begin();
    game.resume = DODGE;
    Soul *s = &game.battle.soul;
    s->x = UINT8_MAX;
    expect_fault(PAUSED, 0);
    s->x = 4;
    s->y = 140;
    expect_fault(DODGE, 0);
    s->y = 4;
    s->limit = 1;
    expect_fault(PAUSED, 0);
    s->limit = 132;
    s->count = 1;
    s->shots[0] = (Shot){UINT8_MAX, 3, 0, 0};
    expect_fault(PAUSED, 0);
    s->shots[0] = (Shot){3, ARENA_H - 3, 0, 0};
    expect_fault(PAUSED, 0);
    puts("ok: unsafe NoClip positions, meters and dialogue sprite IDs rejected before resume");
}

static void lifecycle(void) {
    scripted = true;
    reads = scans = 0;
    engine_shutdown();
    assert(!engine_run() && !engine_init(0) && !begins && !ends && !reads);
    increment = CLOCKS_PER_SEC; /* Every frame late: still one scan and update. */
    assert(engine_init(30) && !engine_init(30) && begins == 1 && reads == 1);
    assert(engine_run() && !engine_run());
    unsigned expected_draws = 0;
    for (unsigned i = 0; i < sizeof script / sizeof script[0]; ++i)
        expected_draws += script[i].redraw != STILL;
    assert(scans == sizeof script / sizeof script[0] && draws == expected_draws && reads == scans);
    expect_state(scans - 1);
    engine_shutdown();
    engine_shutdown();
    assert(ends == 1 && !engine_run());
    game.settings = INSTANT;
    reads = scans = draws = increment = 0;
    assert(engine_init(25) && !game.settings && !engine_run()); /* Stalled clock. */
    assert(scans == 1 && draws == 1);
    engine_shutdown();
    assert(ends == 2 && !engine_run());
    assert(engine_init(20));
    engine_shutdown(); /* Cancel before the first scan. */
    assert(begins == 3 && ends == 3 && scans == 1);
    reads = scans = draws = 0;
    increment = CLOCKS_PER_SEC;
    inject_fault = true;
    assert(engine_init(30) && !engine_run() && game.scene == EXIT);
    assert(scans == 2 && reads == 2 && draws == 1); /* No draw/wait after a fault. */
    engine_shutdown();
    assert(begins == 4 && ends == 4 && !engine_run());
    puts("ok: lifecycle, launch hold, test pause/resume, dirty draws, exit and failure cleanup");
}

void test_engine(void) {
    inputs();
    timing();
    states();
    invalid_states();
    invalid_payloads();
    unsafe_draws();
    lifecycle();
}
