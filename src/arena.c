#include "ui.h"

static const uint8_t spark[2 + 7 * 7] = "\007\007"
    "..LLL.." ".LPPPL." "LPQQQPL" "LPQHQPL" "LPQQQPL" ".LPPPL." "..LLL..";
static const uint8_t soul[2 + 9 * 9] = "\011\011"
    "....I...." "...III..." "..IIHII.." ".IIHHHII." "IIHHHHHII"
    ".JIIHIIJ." "..JIIIJ.." "...JIJ..." "....J....";

enum { AX = 76, AY = 96 };

static void draw_dodge(void) {
    static const char *const pattern_names[] = {
        "Breakers", "Rain", "Quills", "Gusts", "Orbit", "Storm", "Twins"
    };
    const Soul *s = &game.battle.soul;
    if (game.redraw == FULL) {
        frame(AX - 3, AY - 3, ARENA_W + 6, ARENA_H + 6, HAZE);
        center(37, 123, PEACH, pattern_names[s->pattern]);
        center(37, 141, IVORY, "DODGE");
        center(282, 123, SUN, "Time");
        footer("Arrows: dodge    CLEAR: pause");
    }
    frame(AX - 1, AY - 1, ARENA_W + 2, ARENA_H + 2, s->guard ? PEACH : MINT);
    rect(AX, AY, ARENA_W, ARENA_H, INK);
    /* One column per four ticks; the width also signals shorter turns. */
    int timer_x = 282 - (s->limit >> 3);
    rect(timer_x, 140, s->limit >> 2, 5, DENIM);
    rect(timer_x, 140, (s->limit - s->tick + 3) >> 2, 5, SUN);
    const Shot *p = s->shots;
    for (uint8_t i = 0; i < s->count; ++i, ++p) {
        gfx_TransparentSprite_NoClip((const gfx_sprite_t *)spark, AX + p->x - 3, AY + p->y - 3);
    }
    int x = AX + s->x;
    uint8_t y = AY + s->y;
    if (s->guard && (s->guard & 4)) frame(x - 3, y - 3, 7, 7, FOAM);
    else gfx_TransparentSprite_NoClip((const gfx_sprite_t *)soul, (unsigned)(x - 4), y - 4);
    /* Refresh health on both pages after a hit, not on every frame. */
    if (game.redraw == FULL || s->guard + 1 >= GUARD_TICKS) {
        rect(91, 196, 138, 14, NIGHT);
        hp_meter(96, 199);
    }
}

static void draw_strike(void) {
    if (game.redraw == FULL) {
        center(160, 108, IVORY, "Stop the light in the middle!");
        footer("2nd: hit    CLEAR: pause");
    }
    rect(75, 125, 170, 34, NIGHT);
    rect(80, 132, 161, 20, WINE);
    rect(114, 132, 93, 20, RED);
    rect(133, 132, 55, 20, ORANGE);
    rect(151, 132, 19, 20, MINT);
    rect(159, 132, 3, 20, SEA);
    rect(78 + game.battle.cursor, 126, 5, 32, INK);
    rect(79 + game.battle.cursor, 126, 3, 32, IVORY);
}

static void portrait(const Battle *b, const Enemy *e) {
    night_sky();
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
    gfx_SetColor(b->id == VESPER ? DUSK : DENIM);
    gfx_FillCircle_NoClip(160, 55, 30);
    gfx_SetColor(b->id == VESPER ? PLUM : BLUE);
    gfx_FillCircle_NoClip(160, 55, 28);
    rect(110, 81, 100, 3, DENIM);
    rect(125, 84, 70, 2, BLUE);
    sprite(CRAB + b->id, 136, 31, 3);
    star(109, 46, SUN);
    star(213, 66, SUN);
    if (game.scene != DODGE) {
        rect(10, 92, 300, 94, INK);
        frame(10, 92, 300, 94, HAZE);
        hp_meter(96, 199);
        if (game.scene <= MERCY) footer("2nd: choose    DEL: back    CLEAR: pause");
    }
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
        rect(60, 110, 200, 52, NIGHT);
        item_option(60, 110, BUN);
        item_option(60, 142, TEA);
        return;
    }
    rect(16, 151, 288, 21, NIGHT);
    if (game.scene == COMMAND) {
        static const char *const commands[] = {"FIGHT", "ACT", "ITEM", "MERCY"};
        if (game.redraw == FULL) {
            center(160, 111, IVORY, e->intro);
            center(160, 130, ready ? MINT : LILAC, ready ? "Ready for MERCY" : "ACT to earn trust");
        }
        for (uint8_t i = 0; i < 4; ++i) {
            int x = 17 + 72 * i;
            bool on = game.row == i;
            uint8_t color = i == 3 && ready ? MINT : SUN;
            if (on) rect(x, 151, 69, 20, color);
            else frame(x, 151, 69, 20, i == 3 && ready ? MINT : DENIM);
            center(x + 34, 157, on ? INK : IVORY, commands[i]);
        }
    } else {
        bool act = game.scene == ACT;
        if (game.redraw == FULL) {
            center(160, 108, SUN, act ? "ACT" : "MERCY");
            center(160, 128, IVORY, ready ? "They trust you." : e->hint[b->trust]);
        }
        option(20, 151, 136, act ? e->act[0] : "Spare", !game.row);
        option(164, 151, 136, act ? e->act[1] : b->id == VESPER ? "Back" : "Retreat", game.row);
    }
}

void draw_battle(bool panel) {
    const Battle *b = &game.battle;
    const Enemy *e = &enemies[b->id];
    if (game.scene == FALLEN) {
        if (game.redraw == FULL) {
            night_sky();
            sprite(LIGHT, 144, 20, 2);
            heading(65, "LOW TIDE");
            center(160, 105, LILAC, "The lamp can be lit again.");
            footer("Retry restores HP and spent items.");
        }
        rect(74, 131, 172, 49, NIGHT);
        option(74, 131, 172, "Retry", !game.row);
        option(74, 159, 172, "Go to title", game.row);
        return;
    }
    if (game.redraw == FULL) {
        /* Moving among submenus leaves portrait, stats and HP intact. */
        if (!panel) portrait(b, e);
        if (game.scene != DODGE) rect(14, 96, 292, 86, NIGHT);
    }
    switch (game.scene) {
    case DODGE: draw_dodge(); break;
    case STRIKE: draw_strike(); break;
    case RESPONSE: reply(b); break;
    default: choices(b, e); break;
    }
}
