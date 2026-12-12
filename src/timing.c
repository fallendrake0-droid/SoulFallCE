#include <time.h>
#include "timing.h"

/* CEdev v13's CRT configures timer 1; clock() uses a two-sample read. */
_Static_assert(sizeof(clock_t) == 4 && CLOCKS_PER_SEC == 32768,
               "Requires the CE 32-bit crystal clock");
_Static_assert(2 * (MAX_FPS - 1) <= UINT8_MAX, "Frame remainder sum must fit a byte");

bool timing_init(Timing *t, unsigned fps) {
    if (fps < MIN_FPS || fps > MAX_FPS) return false;
    t->fps = (uint8_t)fps;
    t->interval = (uint16_t)((unsigned)CLOCKS_PER_SEC / fps);
    t->remainder = (uint8_t)((unsigned)CLOCKS_PER_SEC % fps);
    t->carry = 0;
    t->frames = 0;
    t->elapsed = t->delta = 0;
    t->last = clock();
    return true;
}

bool timing_finish(Timing *t) {
    if (t->fps < MIN_FPS || t->fps > MAX_FPS || !t->interval) return false;
    /* Both addends are less than fps. Avoid a division every frame. */
    unsigned target = t->interval;
    uint8_t carry = t->carry + t->remainder;
    if (carry >= t->fps) {
        carry -= t->fps;
        ++target;
    }
    /* The CRT disables interrupts. ticksleep also polls, but uses an
       absolute deadline. Subtract instead, and fail on a stopped clock.
       At 48 MHz even 20 Hz allows < 9000 v13 clock() calls per frame. */
    for (unsigned polls = 0; polls < 16384; ++polls) {
        uint32_t now = clock();
        uint32_t delta = now - t->last;
        if (delta < target) continue;
        /* At 32-bit wrap v13 can pick a torn second read (e.g. 00ffffff)
           as the smaller sample. Confirm a wrap before committing it. */
        if (now < t->last && clock() < now) continue;
        t->last = now; /* Late? Drop the debt, never run catch-up updates. */
        t->delta = delta;
        t->elapsed += delta;
        t->carry = carry;
        ++t->frames;
        return true;
    }
    return false;
}
