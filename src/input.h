#ifndef INPUT_H
#define INPUT_H

#include <stdint.h>

/* One bit per physical key. Only the action mask combines the confirms. */
enum Key {
    DOWN = 1, LEFT = 2, RIGHT = 4, UP = 8,
    ENTER = 16, SECOND = 32, CLEAR = 64, BACK = 128,
    OK = SECOND | ENTER
};

typedef struct { uint8_t held, pressed, released; } Input;

uint8_t input_scan(void);
void input_update(Input *input, uint8_t held);

#endif
