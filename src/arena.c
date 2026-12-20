#include "ui.h"

/* GraphX RLET, as in art.c. No per-shot conversion or allocation. */
static const uint8_t spark[] = "\007\007"
    "\002\003LLL\002" "\001\005LPPPL\001"
    "\000\007LPQQQPL" "\000\007LPQHQPL" "\000\007LPQQQPL"
    "\001\005LPPPL\001" "\002\003LLL\002";
static const uint8_t soul[] = "\011\011"
    "\004\001I\004" "\003\003III\003" "\002\005IIHII\002" "\001\007IIHHHII\001" "\000\011IIHHHHHII"
    "\001\007JIIHIIJ\001" "\002\005JIIIJ\002" "\003\003JIJ\003" "\004\001J\004";

enum { AX = 76, AY = 96 };

static void draw_dodge(Trail *old, Trail *other) {
    static const char *const pattern_names[] = {
        "Breakers", "Rain", "Quills", "Gusts", "Orbit", "Storm", "Twins"
    };
    const Soul *s = &game.battle.soul;
    bool full = game.redraw == FULL;
    if (full) {
        frame(AX - 3, AY - 3, ARENA_W + 6, ARENA_H + 6, HAZE);
        center(37, 123, PEACH, pattern_names[s->pattern]);
        center(37, 141, IVORY, "DODGE");
        center(282, 123, SUN, "Time");
        footer("Arrows: dodge    CLEAR: pause");
        rect(AX, AY, ARENA_W, ARENA_H, INK);
    } else {
        /* Erase ALL of this page's old positions before plotting anything.
           The simulation compacts shots on removal; indices are not IDs. */
        gfx_SetColor(INK);
        gfx_FillRectangle_NoClip(AX + old->soul.x - 4, AY + old->soul.y - 4, 9, 9);
        const Position *pos = old->shots;
        for (uint8_t i = 0; i < old->count; ++i, ++pos)
            gfx_FillRectangle_NoClip(AX + pos->x - 3, AY + pos->y - 3, 7, 7);
    }
    bool guarded = s->guard != 0;
    if (full || old->guarded != guarded) {
        frame(AX - 1, AY - 1, ARENA_W + 2, ARENA_H + 2, guarded ? PEACH : MINT);
        old->guarded = guarded;
    }
    /* One column per four ticks. Shrink from this page's last width. */
    int timer_x = 282 - (s->limit >> 3);
    uint8_t time = (s->limit - s->tick + 3) >> 2;
    if (full) {
        rect(timer_x, 140, s->limit >> 2, 5, DENIM);
        rect(timer_x, 140, time, 5, SUN);
    } else if (time < old->time) rect(timer_x + time, 140, old->time - time, 5, DENIM);
    old->time = time;
    const Shot *p = s->shots;
    Position *pos = old->shots;
    old->count = s->count;
    for (uint8_t i = 0; i < s->count; ++i, ++p, ++pos) {
        pos->x = p->x;
        pos->y = p->y;
        gfx_RLETSprite_NoClip((const gfx_rletsprite_t *)spark, AX + p->x - 3, AY + p->y - 3);
    }
    old->soul = (Position){s->x, s->y};
    int x = AX + s->x;
    uint8_t y = AY + s->y;
    if (s->guard & 4) frame(x - 3, y - 3, 7, 7, FOAM);
    else gfx_RLETSprite_NoClip((const gfx_rletsprite_t *)soul, (unsigned)(x - 4), y - 4);
    if (full || old->hp != game.p.hp) {
        rect(91, 196, 138, 14, NIGHT);
        hp_meter(96, 199);
        old->hp = game.p.hp;
    }
    if (full) *other = *old;
}

static void draw_strike(uint8_t page) {
    /* Exclusive right edges of the original, non-overlapping stripes. */
    static const uint8_t bands[][2] = {
        /* Phase 16: the mint zone is exactly the perfect window -
           marker centre 152..168 for cursor 72..88 - and the outer
           bands stay symmetric about the stripe's centre. */
        {114,WINE}, {133,RED}, {152,ORANGE}, {159,MINT}, {162,SEA},
        {169,MINT}, {188,ORANGE}, {207,RED}, {241,WINE}
    };
    int x = 78 + game.battle.cursor;
    int left = 80, right = 241;
    if (game.redraw == FULL) {
        center(160, 108, IVORY, "Stop the light in the middle!");
        footer("2nd: hit    CLEAR: pause");
        game.marker[page ^ 1] = (uint8_t)x;
    } else {
        /* Only the five columns under the old marker need repair. */
        left = game.marker[page];
        right = left + 5;
        rect(left, 126, 5, 32, NIGHT);
        if (left < 80) left = 80;
    }
    for (uint8_t i = 0; i < sizeof bands / sizeof bands[0] && left < right; ++i) {
        int end = bands[i][0];
        if (end <= left) continue;
        if (end > right) end = right;
        rect(left, 132, end - left, 20, bands[i][1]);
        left = end;
    }
    game.marker[page] = (uint8_t)x;
    rect(x, 126, 5, 32, INK);
    rect(x + 1, 126, 3, 32, IVORY);
}

static void stats(const Battle *b, const Enemy *e) {
    rect(0, 0, 320, 23, INK);
    text(10, 8, IVORY, keeper_names[b->id]);
    rect(76, 9, 78, 6, PLUM);
    if (b->hp) rect(76, 9, (b->hp * 78 + e->hp - 1) / e->hp, 6, PEACH);
    gfx_SetTextXY(161, 8);
    gfx_PrintUInt(b->hp, 2);
    gfx_PrintChar('/');
    gfx_PrintUInt(e->hp, 2);
    text(218, 8, LILAC, "Trust");
    for (uint8_t i = 0; i < e->steps; ++i) {
        int x = 266 + 15 * i;
        frame(x, 7, 10, 10, i < b->trust ? MINT : DENIM);
        if (i < b->trust) rect(x + 2, 9, 6, 6, MINT);
    }
}

static void portrait(const Battle *b) {
    night_sky();
    gfx_SetColor(b->id == VESPER ? DUSK : DENIM);
    gfx_FillCircle_NoClip(160, 55, 30);
    gfx_SetColor(b->id == VESPER ? PLUM : BLUE);
    gfx_FillCircle_NoClip(160, 55, 28);
    rect(110, 81, 100, 3, DENIM);
    rect(125, 84, 70, 2, BLUE);
    sprite(keeper_sprite(b->id), 136, 31, 3);
    star(109, 46, SUN);
    star(213, 66, SUN);
}

static void reply(const Battle *b) {
    if (game.redraw == FULL) {
        if (b->damage) {
            text(222, 48, PEACH, "-");
            gfx_PrintUInt(b->damage, 1);
            gfx_PrintString(" HP");
        }
        if (b->outcome == BROKEN || b->outcome == SPARED)
            center(160, 149, b->outcome == BROKEN ? PEACH : MINT, "+2 max HP   +6 HP");
        footer("2nd: next    CLEAR: pause");
    }
    type_text(25, 115);
    if (game.talk.shown == game.talk.length) {
        center(160, 166, SUN, b->outcome == COUNTER ? "2nd > dodge!" : "2nd >");
    }
}

static void choices(const Battle *b, const Enemy *e) {
    bool ready = b->trust == e->steps;
    if (game.scene == ITEM) {
        item_option(60, 110, BUN);
        item_option(60, 142, TEA);
        return;
    }
    if (game.scene == COMMAND) {
        static const char *const commands[] = {"FIGHT", "ACT", "ITEM", "MERCY"};
        if (game.redraw == FULL) {
            center(160, 111, IVORY, e->intro);
            center(160, 130, ready ? MINT : LILAC, ready ? "Ready for MERCY" : "ACT to earn trust");
        }
        for (uint8_t i = 0; i < 4; ++i) {
            if (!dirty_row(i)) continue;
            int x = 17 + 72 * i;
            bool on = game.row == i;
            uint8_t color = i == 3 && ready ? MINT : SUN;
            if (on) rect(x, 151, 69, 20, color);
            else {
                if (game.redraw != FULL) rect(x, 151, 69, 20, NIGHT);
                frame(x, 151, 69, 20, i == 3 && ready ? MINT : DENIM);
            }
            center(x + 34, 157, on ? INK : IVORY, commands[i]);
        }
    } else {
        bool act = game.scene == ACT;
        if (game.redraw == FULL) {
            center(160, 108, SUN, act ? "ACT" : "MERCY");
            center(160, 128, IVORY, ready ? "They trust you." : e->hint[b->trust]);
        }
        option(20, 151, 136, act ? e->act[0] : "Spare", 0);
        option(164, 151, 136, act ? e->act[1] : b->id == VESPER ? "Back" : "Retreat", 1);
    }
}

void draw_battle(uint8_t prior, uint8_t page) {
    const Battle *b = &game.battle;
    const Enemy *e = &enemies[b->id];
    if (game.scene == FALLEN) {
        if (game.redraw == FULL) {
            night_sky();
            sprite(LIGHT, 144, 20, 2);
            heading(65, "LOW TIDE");
            center(160, 105, LILAC, "The lamp can be lit again.");
            footer("Retry restores HP and spent items.");
            rect(74, 131, 172, 49, NIGHT);
        }
        option(74, 131, 172, "Retry", 0);
        option(74, 159, 172, "Go to title", 1);
        return;
    }
    if (game.redraw == FULL) {
        /* Only a new encounter or a resume loses the portrait. ACT and
           FIGHT can change stats on entry to RESPONSE; ITEM can heal. */
        if (!prior) portrait(b);
        if (!prior || game.scene == RESPONSE) stats(b, e);
        bool bottom = prior == DODGE || game.scene == DODGE ||
                      (prior == ITEM && game.scene == RESPONSE);
        if (prior && bottom) lower_sky();
        if (game.scene == DODGE) {
            if (b->damage) rect(222, 48, 50, 8, NIGHT);
        } else {
            if (!prior || bottom) {
                /* A new sky already omitted the stars under the panel. */
                border(10, 92, 300, 94, 4, HAZE);
                hp_meter(96, 199);
            } else rect(14, 96, 292, 86, NIGHT);
            if (game.scene <= MERCY && (!prior || prior >= STRIKE))
                footer("2nd: choose    DEL: back    CLEAR: pause");
        }
    }
    switch (game.scene) {
    case DODGE:
        /* Pass fixed addresses so the eZ80 never multiplies by the trail
           stride inside the draw loop. */
        if (page) draw_dodge(&game.trail[1], &game.trail[0]);
        else draw_dodge(&game.trail[0], &game.trail[1]);
        break;
    case STRIKE: draw_strike(page); break;
    case RESPONSE: reply(b); break;
    default: choices(b, e); break;
    }
}
