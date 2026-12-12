#ifndef SOUL_H
#define SOUL_H

#include <stdint.h>
#include <stdbool.h>

enum { ARENA_W = 168, ARENA_H = 88, SHOT_LIMIT = 24 };
enum Pattern { BREAKERS, RAINFALL, QUILLS, CROSSWIND, ORBIT, STORM, DUAL, PATTERNS };

typedef struct { uint8_t x, y; int8_t dx, dy; } Shot;
typedef struct {
    uint8_t x, y, tick, limit, guard, pattern, power, count;
    Shot shots[SHOT_LIMIT];
} Soul;

void soul_begin(void);
bool soul_step(uint8_t keys);

#endif
