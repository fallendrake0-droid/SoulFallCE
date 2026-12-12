#ifndef DIALOGUE_H
#define DIALOGUE_H

#include <stdint.h>
#include <stdbool.h>

enum Choice { PLAIN, LETTER, FINAL };
typedef struct {
    const char *page, *speaker;
    uint8_t length, shown, face, choice;
} Dialogue;

void begin_text(const char *script);
bool step_text(uint8_t press);
void interact(uint8_t tile);
void talk_step(uint8_t press);
void introduction(void);

#endif
