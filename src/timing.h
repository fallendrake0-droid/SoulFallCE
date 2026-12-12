#ifndef TIMING_H
#define TIMING_H

#include <stdbool.h>
#include <stdint.h>

enum { MIN_FPS = 20, MAX_FPS = 30 };

typedef struct {
    uint32_t last, elapsed, delta; /* 32768 Hz ticks, modulo 2^32 */
    unsigned frames;             /* native unsigned: 24 bits on the CE */
    uint16_t interval;
    uint8_t fps, remainder, carry;
} Timing;

bool timing_init(Timing *time, unsigned fps);
bool timing_finish(Timing *time);

#endif
