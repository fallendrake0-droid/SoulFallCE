#ifndef SAVE_H
#define SAVE_H

#include "world.h"

enum SaveState { MISSING, DAMAGED, READY, RECOVERED };
uint8_t save_load(Player *out);
bool save_write(const Player *p);

#endif
