#ifndef BATTLE_H
#define BATTLE_H

#include "world.h"
#include "soul.h"

typedef struct {
    uint8_t hp, power, steps, order;
    const char *intro, *act[2], *hint[3], *reply[3], *wrong;
    const char *peace, *defeat, *after;
} Enemy;
enum Outcome { CHOOSE, COUNTER, SPARED, BROKEN, ESCAPED };
typedef struct {
    uint8_t id, hp, trust, turn, command, cursor, damage, outcome;
    uint8_t entry_stock[ITEMS];
    Soul soul;
} Battle;

extern const Enemy enemies[KEEPERS];
void battle_start(uint8_t id);
void battle_step(uint8_t keys, uint8_t press);

#endif
