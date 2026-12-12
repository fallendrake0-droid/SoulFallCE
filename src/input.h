#ifndef INPUT_H
#define INPUT_H

#include <stdint.h>

/* Two byte-wide banks avoid 16-bit runtime helpers on eZ80. MODE and
   CLEAR occupy the same column in different KeypadC groups. */
enum AuxKey { AUX_MODE = 64 };
enum Key {
    DOWN = 1, LEFT = 2, RIGHT = 4, UP = 8,
    ENTER = 16, SECOND = 32, CLEAR = 64, BACK = 128,
    ARROWS = DOWN | LEFT | RIGHT | UP, OK = SECOND | ENTER
};

typedef struct { uint8_t held, changed; } KeyState;
typedef struct { KeyState play, aux; } Input;

/* One scan updates both banks. Zero the snapshot before the first scan. */
void input_scan(Input *input);
void input_update(KeyState *input, uint8_t held);

static inline uint8_t input_pressed(const KeyState *input) {
    return input->changed & input->held;
}

static inline uint8_t input_released(const KeyState *input) {
    return input->changed & ~input->held;
}

#endif
