#ifndef SAVE_H
#define SAVE_H

#include "world.h"

enum SaveState { MISSING, DAMAGED, READY, RECOVERED };
uint8_t save_load(Player *out);
bool save_write(const Player *p);
/* CRC-16/CCITT (poly 0x1021, init 0xFFFF) shared by the checkpoint
   and the ending archive records. */
uint16_t sf_crc(const uint8_t *data, uint8_t length);

#endif
