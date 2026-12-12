#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <time.h>
#include <keypadc.h>
#include "engine.h"
#include "game.h"
#include "render.h"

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
    Timing t;
    assert(!timing_init(&t, 0) && !timing_init(&t, 19));
    assert(!timing_init(&t, 31) && !timing_init(&t, UINT_MAX));
    assert(!reads);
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

/* The real engine loop calls these three rendering hooks and kb_Scan.
   Check order, exact masks, and the lack of an idle draw or exit wait. */
typedef struct { uint8_t held, scene, row, redraw; } Step;
static const Step script[] = {
    {ENTER | CLEAR | UP, TITLE, 0, FULL},
    {ENTER | CLEAR | UP, TITLE, 0, STILL},
    {0, TITLE, 0, STILL},
    {UP, TITLE, TEST_ROW, MOTION},
    {UP | SECOND, TEST, 0, FULL},
    {SECOND | ENTER, TEST, 0, MOTION},
    {ENTER, TEST, 0, MOTION},
    {BACK, TITLE, TEST_ROW, FULL},
    {BACK, TITLE, TEST_ROW, STILL},
    {ENTER, TEST, 0, FULL},
    {CLEAR | BACK, EXIT, 0, STILL}
};
static unsigned begins, ends, scans, draws;
static bool scripted;
uint8_t kb_Data[8];

static void expect_state(unsigned index) {
    assert(game.scene == script[index].scene && game.row == script[index].row);
    assert(game.redraw == script[index].redraw);
}

static void set_keys(uint8_t held) {
    /* Include unrelated keys and unused group bits in every scan. */
    kb_Data[1] = 0x5f | (held & SECOND ? 0x20 : 0) | (held & BACK ? 0x80 : 0);
    kb_Data[6] = 0xbe | (held & ENTER ? 0x01 : 0) | (held & CLEAR ? 0x40 : 0);
    kb_Data[7] = 0xf0 | (held & 15);
}

void kb_Scan(void) {
    if (scripted) {
        assert(begins == ends + 1 && scans < sizeof script / sizeof script[0]);
        assert(reads == scans + 1);
        if (scans) expect_state(scans - 1);
        set_keys(script[scans].held);
    }
    ++scans;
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
    uint8_t held = script[i].held, before = i ? script[i - 1].held : held;
    assert(input->held == held && input->pressed == (held & ~before));
    assert(input->released == (before & ~held));
    ++draws;
}

void render_shutdown(void) {
    assert(game.scene == EXIT && begins == ends + 1);
    ++ends;
}

static void inputs(void) {
    assert(OK == (ENTER | SECOND) && sizeof(Input) == 3);
    for (unsigned i = 0; i <= UINT8_MAX; ++i) {
        set_keys((uint8_t)i);
        assert(input_scan() == i && scans == i + 1);
        for (unsigned j = 0; j <= UINT8_MAX; ++j) {
            Input input = {.held = (uint8_t)i};
            input_update(&input, (uint8_t)j);
            assert(input.held == j && input.pressed == (j & ~i));
            assert(input.released == (i & ~j));
            input_update(&input, (uint8_t)j);
            assert(input.held == j && !input.pressed && !input.released);
        }
    }
    puts("ok: all 256 mapped key masks and 65,536 press/hold/release transitions");
}

static void states(void) {
    Input confirm = {.held = SECOND, .pressed = SECOND};
    game_init();
    game_step(&confirm);
    assert(game.scene == TITLE && !game.row);
    game.notice = "test";
    game.row = TEST_ROW;
    game_step(&confirm);
    assert(game.scene == TEST && !game.notice && !game.row);
    screen(UINT8_MAX);
    assert(game.scene == EXIT && game.redraw == STILL);
    game_step(&confirm);
    assert(game.scene == EXIT);
    game.scene = UINT8_MAX;
    game.battle.id = UINT8_MAX; /* Must never dispatch to the battle code. */
    game_step(&confirm);
    assert(game.scene == EXIT);
    game_init();
    screen(PAUSED);
    game.resume = TEST;
    game_step(&confirm);
    assert(game.scene == EXIT);
    game_init();
    screen(PAUSED);
    game.resume = ITEM;
    game.resume_row = UINT8_MAX;
    game_step(&confirm);
    assert(game.scene == EXIT); /* Invalid cursor must not reach stock[]. */
    game_init();
    new_game();
    screen(LEAVE);
    game.resume = FIELD;
    game.row = 1;
    confirm.held |= CLEAR;
    confirm.pressed = confirm.held;
    game_step(&confirm);
    assert(game.scene == PAUSED); /* Cancel wins even on Go to title. */
    puts("ok: boot, title, test, transient cleanup, invalid scenes and resume, terminal exit");
}

static void lifecycle(void) {
    scripted = true;
    reads = scans = 0;
    engine_shutdown();
    assert(!engine_run() && !engine_init(0) && !begins && !ends && !reads);
    increment = CLOCKS_PER_SEC; /* Every frame late: still one scan and update. */
    assert(engine_init(30) && !engine_init(30) && begins == 1 && reads == 1);
    assert(engine_run() && !engine_run());
    assert(scans == sizeof script / sizeof script[0] && draws == 7 && reads == scans);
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
    puts("ok: lifecycle, launch hold, one scan/update, dirty draws, exit and failure cleanup");
}

void test_engine(void) {
    inputs();
    timing();
    states();
    lifecycle();
}
