#ifndef DIALOGUE_H
#define DIALOGUE_H

#include <stdint.h>
#include <stdbool.h>

enum Choice { PLAIN, LETTER, FINAL };
typedef struct {
    const char *page, *speaker;
    /* Phase 17: one optional authored follow-up page (Pip/Fen/keeper
       reactions). Transient like facing and walk: never saved, cleared
       by begin_text, popped by step_text exactly like a form feed. */
    const char *more;
    uint8_t length, shown, face, choice;
} Dialogue;

void begin_text(const char *script);
bool step_text(uint8_t press);
void interact(uint8_t tile);
void talk_step(uint8_t press);
void introduction(void);

#endif
