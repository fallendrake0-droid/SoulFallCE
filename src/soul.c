#include "game.h"

static void spawn(Soul *s, uint8_t x, uint8_t y, int8_t dx, int8_t dy) {
    if (s->count == SHOT_LIMIT) return;
    if (TEMPEST_ON) {
        /* Tempest pushes every non-zero component one unit further in
           the direction it already travels. The arithmetic stays in
           int and clamps to int8_t, so no velocity can wrap even if a
           future pattern spawns near the type's limits. */
        int nx = dx > 0 ? dx + 1 : dx < 0 ? dx - 1 : dx;
        int ny = dy > 0 ? dy + 1 : dy < 0 ? dy - 1 : dy;
        if (nx > 127) nx = 127;
        if (nx < -128) nx = -128;
        if (ny > 127) ny = 127;
        if (ny < -128) ny = -128;
        dx = (int8_t)nx;
        dy = (int8_t)ny;
    }
    /* Phase 16 fairness: a shot must never spawn inside the soul's
       10x10 collision box - the player would have no reaction time.
       Push it out along x, ahead of its own travel direction (idle
       shots move right). The push always clears the box by 11 px and
       stays inside the arena for every spawn site in the tables. */
    if ((unsigned)(x - s->x + 5) <= 10u && (unsigned)(y - s->y + 5) <= 10u)
        x = dx >= 0 ? (uint8_t)(s->x + 6) : (uint8_t)(s->x - 16);
    Shot *p = &s->shots[s->count++];
    p->x = x;
    p->y = y;
    p->dx = dx;
    p->dy = dy;
}

/* Lane walls always leave at least two adjacent lanes open. */
static void wall(Soul *s, uint8_t wave, bool reverse) {
    static const uint8_t gap[] = {1, 4, 0, 3};
    uint8_t skip = gap[wave & 3];
    for (uint8_t i = 0; i < 7; ++i) {
        if (i >= skip && i < skip + (s->pattern == BREAKERS ? 3 : 2)) continue;
        spawn(s, reverse ? ARENA_W - 4 : 3, 8 + 12 * i, reverse ? -3 : 3, 0);
    }
}

static void rain(Soul *s, uint8_t wave) {
    for (uint8_t x = wave & 1 ? 14 : 28; x < ARENA_W; x += 28) spawn(s, x, 3, 0, 2);
}

static void fan(Soul *s, bool reverse) {
    for (int8_t i = -2; i <= 2; ++i) {
        spawn(s, reverse ? ARENA_W - 4 : 3, ARENA_H / 2, reverse ? -3 : 3, i);
    }
}

static void volley(Soul *s, uint8_t beat) {
    uint8_t wave = beat >> 5;
    switch (s->pattern) {
    case BREAKERS: wall(s, wave, false); break;
    case RAINFALL: rain(s, beat >> 4); break;
    case QUILLS: fan(s, wave & 1); break;
    case CROSSWIND: wall(s, wave, wave & 1); break;
    case ORBIT:
        /* Eight points converge on the centre, then pass through it. */
        for (int8_t i = -1; i <= 1; ++i) {
            uint8_t x = (uint8_t)(84 + i * 40); /* 44, 84, 124 */
            spawn(s, x, 4, -i * 2, 2);
            spawn(s, x, 84, -i * 2, -2);
        }
        spawn(s, 24, 44, 3, 0);
        spawn(s, 144, 44, -3, 0);
        break;
    case STORM:
        if (beat & 16) rain(s, wave);
        else wall(s, wave, wave & 1);
        break;
    case DUAL: fan(s, false); fan(s, true); break;
    }
}

void soul_begin(void) {
    static const uint8_t attacks[KEEPERS][ATTACK_CYCLE] = {
        {BREAKERS, BREAKERS, RAINFALL}, {RAINFALL, BREAKERS, RAINFALL},
        {QUILLS, RAINFALL, QUILLS}, {CROSSWIND, DUAL, CROSSWIND},
        {ORBIT, STORM, DUAL},
        /* Morrow (Phase 12) reuses existing deterministic patterns. */
        {STORM, QUILLS, STORM}
    };
    Battle *b = &game.battle;
    Soul *s = &b->soul;
    s->x = ARENA_W / 2;
    s->y = ARENA_H / 2;
    s->guard = s->tick = s->count = 0;
    /* Phase 16: each ACT phase-shifts the three-attack cycle, so the
       barrage evolves as trust grows instead of repeating the same
       order every lap. turn < 3 and trust <= ATTACK_CYCLE, so the
       index always stays inside the table. */
    s->pattern = attacks[b->id][(b->turn + b->trust) % ATTACK_CYCLE];
    if (++b->turn == ATTACK_CYCLE) b->turn = 0;
    s->limit = (b->id < GALE ? 132 : 164) - b->trust * 12;
    /* Standard keeps the base power; Gentle subtracts one; Tempest
       adds one after charm mitigation, so Shell and Tideglass each
       net -1 in every mode they are equipped in. GENTLE and TEMPEST
       never stack, and Tideglass mirrors Shell exactly here. */
    s->power = enemies[b->id].power + TEMPEST_ON -
               ((game.p.charm == SHELL) || (game.p.charm == TIDEGLASS)) -
               !!(game.settings & GENTLE);
    screen(DODGE);
}

static uint8_t move_axis(uint8_t pos, int step, uint8_t extent) {
    int next = pos + step;
    if (next < 4) return 4;
    if (next > extent - 5) return extent - 5;
    return (uint8_t)next;
}

bool soul_step(uint8_t keys) {
    Soul *s = &game.battle.soul;
    game.redraw = MOTION;
    int dx = !!(keys & RIGHT) - !!(keys & LEFT);
    int dy = !!(keys & DOWN) - !!(keys & UP);
    int speed = dx && dy ? 2 : 3;
    if (dx) s->x = move_axis(s->x, dx > 0 ? speed : -speed, ARENA_W);
    if (dy) s->y = move_axis(s->y, dy > 0 ? speed : -speed, ARENA_H);
    if (s->guard) --s->guard;
    if (s->tick >= 12 && s->tick + 28 < s->limit) {
        uint8_t beat = s->tick - 12;
        uint8_t mask = s->pattern == RAINFALL || s->pattern == STORM ? 15 : 31;
        if (!(beat & mask)) volley(s, beat);
    }
    /* Dense prefix: removing an out-of-bounds shot costs one four-byte
       replacement. Process each original shot once, only advancing p
       for survivors: the replacement is itself an unprocessed shot. */
    Shot *p = s->shots;
    for (uint8_t left = s->count; left; --left) {
        p->x += p->dx;
        p->y += p->dy;
        if (p->x < 3 || p->x >= ARENA_W - 3 || p->y < 3 || p->y >= ARENA_H - 3) {
            *p = s->shots[--s->count];
            continue;
        }
        if (!s->guard && (unsigned)(p->x - s->x + 5) <= 10u &&
                         (unsigned)(p->y - s->y + 5) <= 10u) {
            game.p.hp = game.p.hp > s->power ? game.p.hp - s->power : 0;
            s->guard = GUARD_TICKS;
        }
        ++p;
    }
    if (++s->tick >= s->limit || !game.p.hp) {
        s->count = 0;
        return true;
    }
    return false;
}
