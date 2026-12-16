#include "game.h"

enum { STRIKE_END = 160, STRIKE_STEP = 4 };

/* Check scene-owned indices before dispatch, including the first draw
   after resume. The field reuses these bytes for a walking patch. */
bool battle_ready(uint8_t scene) {
    const Battle *b = &game.battle;
    if (b->id >= KEEPERS || b->turn >= ATTACK_CYCLE || b->command >= COMMAND_ROWS)
        return false;
    const Enemy *e = &enemies[b->id];
    /* Evaluate both bounds: v13 otherwise computes the table address twice. */
    if ((b->hp > e->hp) | (b->trust > e->steps)) return false;
    if (scene == RESPONSE) {
        if (b->outcome == BROKEN) return !b->hp;
        return b->outcome <= ESCAPED && b->hp;
    }
    if (!b->hp) return false;
    if (scene == STRIKE) return b->cursor <= STRIKE_END && b->cursor % STRIKE_STEP == 0;
    if (scene == DODGE) {
        const Soul *s = &b->soul;
        if (s->pattern >= PATTERNS || s->tick >= s->limit || (s->limit & 3) ||
            s->count > SHOT_LIMIT || s->x < 4 || s->x >= ARENA_W - 4 ||
            s->y < 4 || s->y >= ARENA_H - 4) return false;
        /* During motion soul_step removes out-of-bounds shots before
           drawing. Resume has no such pass; check its live prefix once. */
        if (game.scene != DODGE) {
            const Shot *p = s->shots;
            for (uint8_t i = 0; i < s->count; ++i, ++p) {
                if (p->x < 3 || p->x >= ARENA_W - 3 || p->y < 3 || p->y >= ARENA_H - 3)
                    return false;
            }
        }
    }
    return true;
}

static void commands(void) {
    screen(COMMAND);
    game.row = game.battle.command;
}

void battle_start(uint8_t id) {
    Battle *b = &game.battle;
    b->id = id;
    b->hp = enemies[id].hp;
    b->trust = b->turn = b->command = 0;
    b->entry_stock[BUN] = game.p.stock[BUN];
    b->entry_stock[TEA] = game.p.stock[TEA];
    commands();
}

static void response(const char *s, uint8_t outcome) {
    game.battle.outcome = outcome;
    game.battle.damage = 0;
    begin_text(s);
    screen(RESPONSE);
}

static void resolve(void) {
    Battle *b = &game.battle;
    switch (b->outcome) {
    case COUNTER: soul_begin(); break;
    case CHOOSE: commands(); break;
    case ESCAPED: screen(FIELD); break;
    default:
        game.p.cleared |= BIT(b->id);
        if (b->outcome == SPARED) game.p.spared |= BIT(b->id);
        heal(6);
        screen(FIELD);
        break;
    }
}

static void strike(void) {
    Battle *b = &game.battle;
    int d = b->cursor - STRIKE_END / 2;
    if (d < 0) d = -d;
    /* The whole mint stripe, not just its exact centre, is perfect. */
    uint8_t damage = d <= 8 ? 13 : (uint8_t)(3 + ((STRIKE_END / 2 - d) >> 3));
    /* Only the equipped charm applies: Lens adds two, Tideglass one. */
    if (game.p.charm == LENS) damage += 2;
    else if (game.p.charm == TIDEGLASS) ++damage;
    b->trust = 0; /* A hit breaks trust, even after mercy was unlocked. */
    if (damage >= b->hp) {
        damage = b->hp;
        b->hp = 0;
        response(enemies[b->id].defeat, BROKEN);
    } else {
        b->hp -= damage;
        response(d <= 8 ? "A perfect flash!" : "The lamp spits fire.", COUNTER);
    }
    b->damage = damage;
}

static void action(void) {
    Battle *b = &game.battle;
    const Enemy *e = &enemies[b->id];
    bool ready = b->trust == e->steps;
    switch (game.scene) {
    case COMMAND:
        b->command = game.row;
        b->cursor = 0;
        screen(game.row == 0 ? STRIKE : game.row == 1 ? ACT : game.row == 2 ? ITEM : MERCY);
        break;
    case ACT:
        if (ready) response("They trust you. Offer MERCY.", CHOOSE);
        else if (game.row != ((e->order >> b->trust) & 1)) response(e->wrong, COUNTER);
        else {
            const char *line = e->reply[b->trust++];
            response(line, b->trust == e->steps ? CHOOSE : COUNTER);
            if (b->trust == e->steps) b->command = 3;
        }
        break;
    case ITEM:
        if (use_item(game.row)) response(game.row == BUN ? "Warm bread, cold sea air." : "Light fills your lungs.", COUNTER);
        else response(game.p.stock[game.row] ? "Your HP is full." : "Your pocket is empty.", CHOOSE);
        break;
    case MERCY:
        if (game.row) {
            if (b->id == VESPER) commands();
            else response("You slip out with the undertow.", ESCAPED);
        } else if (ready) response(e->peace, SPARED);
        else response(e->hint[b->trust], CHOOSE);
        break;
    }
}

void battle_step(uint8_t keys, uint8_t press) {
    Battle *b = &game.battle;
    switch (game.scene) {
    case STRIKE:
        if (press & OK) strike(); /* Test the marker actually on the LCD. */
        else if (b->cursor == STRIKE_END) response("The light goes wide!", COUNTER);
        else {
            b->cursor += STRIKE_STEP;
            game.redraw = MOTION;
        }
        break;
    case RESPONSE:
        if (step_text(press)) resolve();
        break;
    case DODGE:
        if (soul_step(keys)) {
            if (!game.p.hp) screen(FALLEN);
            else commands();
        }
        break;
    case FALLEN:
        if (press & OK) {
            if (game.row) title_screen();
            else {
                game.p.stock[BUN] = b->entry_stock[BUN];
                game.p.stock[TEA] = b->entry_stock[TEA];
                game.p.hp = max_hp(&game.p);
                battle_start(b->id);
            }
        } else select_row(press);
        break;
    default:
        if ((press & BACK) && game.scene != COMMAND) commands();
        else if (press & OK) action();
        else select_row(press);
        break;
    }
}
