#include <fileioc.h>
#include <stddef.h>
#include <string.h>
#include "archive.h"
#include "save.h" /* sf_crc */
#include "game.h" /* enum Ending */

/* Two independent archive AppVars, separate from SFCEVA/SFCEVB. Opening
   one with "w" deletes it immediately, so only the older copy is ever
   replaced and a good record is never truncated first. */
static const char names[][8] = {"SFCETA", "SFCETB"};
enum { FORMAT = 1, SEQUENCE = 3, MASK = 4, CRC = 5, RECORD = 7, VALID_MASK = ARCHIVE_VALID_MASK };
/* Internal only: an uncertain read must not look like a missing file. */
enum { READ_FAILED = 255 };
typedef struct { uint8_t data[RECORD]; } Slot;

static void encode(uint8_t *d, uint8_t mask, uint8_t serial) {
    d[0] = 'S'; d[1] = 'E'; d[2] = FORMAT; d[3] = serial;
    d[4] = mask & VALID_MASK;
    uint16_t crc = sf_crc(d, CRC);
    d[CRC] = (uint8_t)crc;
    d[CRC + 1] = crc >> 8;
}

static uint8_t read_slot(uint8_t index, Slot *slot) {
    uint8_t f = ti_Open(names[index], "r");
    if (!f) return os_ChkFindSym(OS_TYPE_APPVAR, names[index], NULL, NULL) ? READ_FAILED
                                                                          : ARCHIVE_MISSING;
    uint8_t *d = slot->data;
    /* FileIOC returns -1 on a failed size lookup. Never mistake that for
       a damaged record it is safe to replace. Always close the slot. */
    uint16_t size = ti_GetSize(f);
    bool failed = size == UINT16_MAX || (size == RECORD && ti_Read(d, RECORD, 1, f) != 1);
    if (!ti_Close(f) || failed) return READ_FAILED;
    if (size != RECORD || d[0] != 'S' || d[1] != 'E' || d[2] != FORMAT ||
        (d[MASK] & ~VALID_MASK) ||
        sf_crc(d, CRC) != (d[CRC] | ((uint16_t)d[CRC + 1] << 8))) return ARCHIVE_DAMAGED;
    return ARCHIVE_READY;
}

/* State of both copies. READ_FAILED means the ordering or even the
   existence of a copy is uncertain, so no write may proceed. When two
   valid records cannot be ordered safely (equal sequences with different
   masks, or a difference of exactly 128), *unsafe is set and slot carries
   the union of both masks: unlock bits only ever grow, so the union stays
   truthful while the caller refuses to write. */
static uint8_t latest(Slot *slot, uint8_t *target, bool *unsafe) {
    Slot other;
    uint8_t a = read_slot(0, slot), b = read_slot(1, &other);
    if (a == READ_FAILED || b == READ_FAILED) {
        /* One good copy is enough to read; never enough to write. */
        if (a != ARCHIVE_READY && b != ARCHIVE_READY) return READ_FAILED;
        if (target) return READ_FAILED;
    }
    if (a != ARCHIVE_READY && b != ARCHIVE_READY) {
        if (target) *target = a != ARCHIVE_MISSING && b == ARCHIVE_MISSING;
        return a == ARCHIVE_MISSING && b == ARCHIVE_MISSING ? ARCHIVE_MISSING
                                                            : ARCHIVE_DAMAGED;
    }
    if (a == ARCHIVE_READY && b == ARCHIVE_READY) {
        uint8_t diff = (uint8_t)(other.data[SEQUENCE] - slot->data[SEQUENCE]);
        if (diff == 128 || (diff == 0 && other.data[MASK] != slot->data[MASK])) {
            if (unsafe) {
                *unsafe = true;
                slot->data[MASK] |= other.data[MASK];
            }
            if (target) *target = 0; /* Refuse the write; ordering unknown. */
            return ARCHIVE_READY;
        }
    }
    /* Consecutive serial numbers are compared modulo 256, including 255 -> 0. */
    bool use_b = b == ARCHIVE_READY &&
                 (a != ARCHIVE_READY ||
                  (uint8_t)(other.data[SEQUENCE] - slot->data[SEQUENCE]) < 128);
    if (use_b) *slot = other;
    if (target) *target = !use_b;
    uint8_t backup = use_b ? a : b;
    /* Only two intact copies are READY; one valid plus one missing,
       damaged or unreadable copy is a degraded RECOVERED archive. */
    return backup == ARCHIVE_READY ? ARCHIVE_READY : ARCHIVE_RECOVERED;
}

uint8_t archive_load(uint8_t *ending_mask) {
    Slot slot;
    bool unsafe = false;
    uint8_t state = latest(&slot, NULL, &unsafe);
    uint8_t status, mask = 0;
    if (state == READ_FAILED) status = ARCHIVE_IO_ERROR;
    else if (state == ARCHIVE_MISSING) status = ARCHIVE_MISSING;
    else if (state == ARCHIVE_DAMAGED) status = ARCHIVE_DAMAGED;
    else {
        mask = slot.data[MASK] & VALID_MASK;
        status = state;
    }
    if (unsafe) {
        /* slot holds the union of both valid masks (see latest()). */
        status = ARCHIVE_IO_ERROR;
        mask = slot.data[MASK] & VALID_MASK;
    }
    if (ending_mask) *ending_mask = mask;
    return status;
}

bool archive_record(uint8_t ending, uint8_t *ending_mask) {
    /* ENDING_COUNT is the first invalid id: TIDELIGHT (6) records
       normally, 7.. never reach storage. */
    if (ending >= ENDING_COUNT) return false;
    Slot previous, next;
    uint8_t index;
    bool unsafe = false;
    uint8_t state = latest(&previous, &index, &unsafe);
    /* Fail closed: a damaged archive is never silently replaced, and an
       uncertain read or ordering never chooses a copy to overwrite. */
    if (state == READ_FAILED || state == ARCHIVE_DAMAGED || unsafe) return false;
    uint8_t mask = state == ARCHIVE_MISSING ? 0 : previous.data[MASK] & VALID_MASK;
    if (mask & (uint8_t)(1u << ending)) {
        /* Already recorded in a verified copy: idempotent success. */
        if (ending_mask) *ending_mask = mask;
        return true;
    }
    encode(next.data, (uint8_t)(mask | (1u << ending)),
           state == ARCHIVE_MISSING ? 0 : (uint8_t)(previous.data[SEQUENCE] + 1));
    void *free_start;
    if (os_MemChk(&free_start) < RECORD + 64) return false;
    uint8_t f = ti_Open(names[index], "w");
    if (!f) return false;
    bool wrote = ti_Write(next.data, RECORD, 1, f) == 1;
    bool ok = ti_Close(f) && wrote && read_slot(index, &previous) == ARCHIVE_READY &&
              !memcmp(next.data, previous.data, RECORD);
    /* Success is only reported after the record was read back whole. */
    if (ok && ending_mask) *ending_mask = next.data[MASK];
    return ok;
}
