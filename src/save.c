#include <fileioc.h>
#include <stddef.h>
#include <string.h>
#include "save.h"

/* Two independent AppVars: opening one with "w" deletes it immediately.
   Only replace the older copy; never truncate our latest good checkpoint. */
static const char names[][8] = {"SFCEVA", "SFCEVB"};
enum { FORMAT = 1, SEQUENCE = 3, PAYLOAD = 4, CRC = 16, RECORD = 18 };
/* Internal only: on I/O errors we can still load the other slot, but
   cannot safely decide which one to truncate. */
enum { READ_FAILED = 255 };
typedef struct { uint8_t data[RECORD]; } Slot;

/* Format 1 stores the twelve byte-sized Player fields in declaration
   order. Detect padding or a layout change before copying that payload.
   Offset 8 is the progress byte: the four cache bits from 1.0, the
   three Phase 8 memory flags, and — since Phase 13 — bit 7 for the
   Glass Song resonance. PROGRESS_FLAGS now covers all eight bits, but
   bit 7 is only valid with its Echo and Vesper prerequisites below,
   so bare-bit-7 records (which no 12.2 binary ever wrote) are still
   rejected and 1.0-7.2 records (cache bits only) validate unchanged. */
_Static_assert(sizeof(Player) == CRC - PAYLOAD && offsetof(Player, room) == 0 &&
               offsetof(Player, x) == 1 && offsetof(Player, y) == 2 && offsetof(Player, hp) == 3 &&
               offsetof(Player, stock) == 4 && BUN == 0 && TEA == 1 && ITEMS == 2 &&
               offsetof(Player, cleared) == 6 &&
               offsetof(Player, spared) == 7 && offsetof(Player, progress) == 8 &&
               offsetof(Player, letter) == 9 && offsetof(Player, tune) == 10 &&
               offsetof(Player, charm) == 11, "Save format 1 layout changed");

/* CRC-16/CCITT over `length` bytes: poly 0x1021, init 0xFFFF. Shared
   with the ending archive so both records compute it identically. */
uint16_t sf_crc(const uint8_t *s, uint8_t length) {
    uint16_t crc = 0xffff;
    for (uint8_t i = 0; i < length; ++i) {
        crc ^= (uint16_t)s[i] << 8;
        for (uint8_t j = 0; j < 8; ++j)
            crc = (uint16_t)((crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0));
    }
    return crc;
}

static void encode(uint8_t *d, const Player *p, uint8_t serial) {
    d[0] = 'S'; d[1] = 'F'; d[2] = FORMAT; d[3] = serial;
    memcpy(d + PAYLOAD, p, sizeof *p);
    uint16_t crc = sf_crc(d, CRC);
    d[CRC] = (uint8_t)crc;
    d[CRC + 1] = crc >> 8;
}

static void decode(Player *p, const uint8_t *d) {
    memcpy(p, d + PAYLOAD, sizeof *p);
}

static bool valid(const Player *p) {
    uint8_t done = p->cleared;
    if (!can_stand(p->room, p->x, p->y) || !p->hp || p->hp > max_hp(p) ||
        (done & ~ALL_KEEPERS) || (p->spared & ~done) || (p->progress & ~PROGRESS_FLAGS) ||
        p->stock[BUN] > (p->progress & BIT(BEACH) ? 4 : 2) ||
        p->stock[TEA] > 1 + count_bits(p->progress & (BIT(LOCKS) | BIT(STAIR))) ||
        p->tune > 3 || p->letter > DELIVERED ||
        /* Charm 3 (Tideglass) validates through the shared unlock rule:
           all three memory Echoes, never a spare count. Values above 3
           are rejected by the same bounds check. */
        !charm_unlocked(p, p->charm)) return false;
    if (!(done & BIT(CLACK)) && (p->room >= QUAY || done || p->tune ||
        p->letter == DELIVERED || (p->progress & (BIT(GROTTO) | BIT(STAIR))))) return false;
    if ((done & BIT(BRIAR)) && p->tune != 3) return false;
    if ((done & BRANCHES) != BRANCHES &&
        (p->room >= STAIR || (done & BIT(GALE)) || (p->progress & BIT(STAIR)))) return false;
    if (!(done & BIT(GALE)) && (p->room == CROWN || (done & BIT(VESPER)))) return false;
    /* Phase 12: Glass Shoal and Morrow are reachable only after Vesper
       is resolved. The room rule rejects a shoal checkpoint and the
       keeper rule rejects Morrow's bit (defeated or spared) before
       Vesper; old binaries reject both on their own bounds checks
       (room 7 >= their ROOM_COUNT, bit 5 outside their ALL_KEEPERS). */
    if (!(done & BIT(VESPER)) &&
        (p->room == SHOAL || (done & BIT(MORROW)) || (p->spared & BIT(MORROW))))
        return false;
    /* Phase 13: the Glass Song resonance (progress bit 7) is only
       reachable with all three Echoes carried and Vesper resolved —
       the same story state that opens the Shoal itself. Morrow may be
       unresolved, defeated or spared, and the equipped charm need not
       stay Tideglass once the song is sung; old binaries reject bit 7
       outright because their mask stopped at 0x7f (one-way extension). */
    if ((p->progress & SHOAL_RESONANCE) &&
        ((p->progress & MEMORY_FLAGS) != MEMORY_FLAGS || !(done & BIT(VESPER))))
        return false;
    return true;
}

static uint8_t read_slot(uint8_t index, Slot *slot) {
    uint8_t f = ti_Open(names[index], "r");
    if (!f) return os_ChkFindSym(OS_TYPE_APPVAR, names[index], NULL, NULL) ? READ_FAILED : MISSING;
    uint8_t *d = slot->data;
    /* FileIOC returns -1 on a failed size lookup. Never mistake that for
       a damaged record which it's safe to replace. Always close the slot. */
    uint16_t size = ti_GetSize(f);
    bool failed = size == UINT16_MAX || (size == RECORD && ti_Read(d, RECORD, 1, f) != 1);
    if (!ti_Close(f) || failed) return READ_FAILED;
    if (size != RECORD || d[0] != 'S' || d[1] != 'F' || d[2] != FORMAT ||
        sf_crc(d, CRC) != (d[CRC] | ((uint16_t)d[CRC + 1] << 8))) return DAMAGED;
    Player p;
    decode(&p, d);
    return valid(&p) ? READY : DAMAGED;
}

/* A NULL target requests a read only. Otherwise return the safe slot to
   write next, preferring a missing slot if neither record is usable.
   Phase 18: one good copy is enough to read (RECOVERED); any uncertain
   read that leaves nothing usable, and every uncertain read when a
   write is requested, fails closed as READ_FAILED — the archive's
   rule, so "damaged" is never claimed on I/O evidence alone. */
static uint8_t latest(Slot *slot, uint8_t *target) {
    Slot other;
    uint8_t a = read_slot(0, slot), b = read_slot(1, &other);
    if ((a == READ_FAILED || b == READ_FAILED) &&
        (target || (a != READY && b != READY))) return READ_FAILED;
    if (a != READY && b != READY) {
        if (target) *target = a != MISSING && b == MISSING;
        return a == MISSING && b == MISSING ? MISSING : DAMAGED;
    }
    /* Consecutive serial numbers are compared modulo 256, including 255 -> 0. */
    bool use_b = b == READY && (a != READY || (uint8_t)(other.data[SEQUENCE] - slot->data[SEQUENCE]) < 128);
    if (use_b) *slot = other;
    if (target) *target = !use_b;
    uint8_t backup = use_b ? a : b;
    return backup == READY || backup == MISSING ? READY : RECOVERED;
}

uint8_t save_load(Player *out) {
    Slot slot;
    uint8_t state = latest(&slot, NULL);
    /* Phase 18: an uncertain read is its own status, never DAMAGED,
       and never decodes unverified bytes into the caller's Player. */
    if (state == READ_FAILED) return IO_ERROR;
    if (out && save_usable(state)) decode(out, slot.data);
    return state;
}

bool save_write(const Player *p) {
    Slot previous, next;
    uint8_t index;
    if (!p || !valid(p)) return false;
    uint8_t state = latest(&previous, &index);
    if (state == READ_FAILED) return false;
    encode(next.data, p, save_usable(state)
                             ? (uint8_t)(previous.data[SEQUENCE] + 1) : 0);
    /* Compare only player bytes: the serial and its CRC have changed.
       A recovered record still needs a write to repair the other copy. */
    if (state == READY && !memcmp(next.data + PAYLOAD, previous.data + PAYLOAD, CRC - PAYLOAD))
        return true;
    void *free_start;
    if (os_MemChk(&free_start) < RECORD + 64) return false;
    uint8_t f = ti_Open(names[index], "w");
    if (!f) return false;
    bool wrote = ti_Write(next.data, RECORD, 1, f) == 1;
    return ti_Close(f) && wrote && read_slot(index, &previous) == READY &&
           !memcmp(next.data, previous.data, RECORD);
}
