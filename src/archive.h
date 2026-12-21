#ifndef ARCHIVE_H
#define ARCHIVE_H

#include <stdbool.h>
#include <stdint.h>

/* The ending archive lives in its own two AppVars (SFCETA/SFCETB) and is
   completely independent of the twelve-byte player checkpoint. Nothing
   here is stored inside Player or the save format. */
enum ArchiveStatus {
    ARCHIVE_MISSING,   /* Both copies absent: a genuinely empty archive. */
    ARCHIVE_READY,     /* Both copies valid. */
    ARCHIVE_RECOVERED, /* One valid copy; the other is damaged, absent
                          or unreadable. Reads work; writes repair it. */
    ARCHIVE_DAMAGED,   /* Records exist but none is usable. Fail closed. */
    ARCHIVE_IO_ERROR   /* Uncertain I/O or an unsafe copy ordering. */
};

/* Read both copies once (title entry). Fills *ending_mask with the bits
   known to be unlocked:0 when nothing trustworthy is readable, or the
   union of both valid records when their ordering is ambiguous (unlock
   bits only ever grow, so the union is still truthful). */
uint8_t archive_load(uint8_t *ending_mask);

/* The seven valid ending bits (0..6) of format 1: ids 0..4 keep their
   pre-11.2 meanings, id 5 is DAYBREAK and id 6 is TIDELIGHT (Phase 14).
   Records written by 1.0-7.2 carry only bits 0..3 and stay valid; bit 7
   is rejected everywhere, so no pre-14.2 record can be mistaken for a
   completion the archive never verified. */
#define ARCHIVE_VALID_MASK 0x7f

/* Persist one ending (0..6). Idempotent when already unlocked; on any
   failure *ending_mask is left untouched and false is returned, so a
   failed write never marks an ending as archived. On success *ending_mask
   holds the verified record read back from storage. */
bool archive_record(uint8_t ending, uint8_t *ending_mask);

#endif
