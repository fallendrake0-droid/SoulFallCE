#ifndef SAVE_H
#define SAVE_H

#include "world.h"

/* Phase 18: IO_ERROR is appended so an uncertain read is never
   reported as DAMAGED. Only READY and RECOVERED carry a usable
   Player; every other status leaves the output untouched. The
   subtraction form is exactly "state in [READY, RECOVERED]" for
   every enum value (unsigned wrap keeps 0, 1 and 4 outside). */
enum SaveState { MISSING, DAMAGED, READY, RECOVERED, IO_ERROR };
#define save_usable(s) ((uint8_t)((s) - READY) <= (uint8_t)(RECOVERED - READY))
/* Read both copies. NULL is a supported read-only probe (title row).
   On READY/RECOVERED *out receives the verified newest Player; on
   MISSING/DAMAGED/IO_ERROR *out is never written. */
uint8_t save_load(Player *out);
/* Write one verified checkpoint. NULL is rejected. The caller's Player
   is never modified, and success is only reported after the new record
   was read back whole; a failure leaves the previous good copy as the
   newest usable record. */
bool save_write(const Player *p);
/* CRC-16/CCITT (poly 0x1021, init 0xFFFF) shared by the checkpoint
   and the ending archive records. */
uint16_t sf_crc(const uint8_t *data, uint8_t length);

#endif
