#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <fileioc.h>
#include "game.h"
#include "save.h"
#include "archive.h"

typedef struct {
    uint8_t data[64];
    uint16_t size;
    bool exists;
} AppVar;

/* Four exact-name slots: the two player checkpoints (SFCEVA/B) and the
   two ending-archive copies (SFCETA/B). The archive never shares a slot
   with a checkpoint, so no name index can alias across the two. */
static AppVar vars[4];
static void fix_save_crc(uint8_t slot);
static uint8_t active, fail_size;
static bool fail_open, fail_lookup, short_write, fail_read, fail_close, low_ram;
static unsigned writes;
/* Phase 18: per-slot failure masks (bit i = slot i) and an explicit
   torn-write length. write_len < 0 keeps the historical full-write or
   short_write behaviour; 0..n truncates that write to n bytes. */
static uint8_t fail_open_slots, fail_ro_slots, fail_read_slots;
static uint8_t fail_close_slots, fail_wclose_slots;
static bool opened_write;
static int write_len = -1;
/* Which AppVar each operation touched: OP_* bits per slot plus the
   set of slots any open attempt reached, so a test can prove no
   cross-AppVar write ever happened. */
enum { OP_OPEN_R = 1, OP_OPEN_W = 2, OP_READ = 4, OP_WRITE = 8, OP_CLOSE = 16 };
static uint8_t ops[4], touched;
static void ops_clear(void) {
    memset(ops, 0, sizeof ops);
    touched = 0;
}

static int slot_of(const char *name) {
    if (!strcmp(name, "SFCEVA")) return 0;
    if (!strcmp(name, "SFCEVB")) return 1;
    if (!strcmp(name, "SFCETA")) return 2;
    if (!strcmp(name, "SFCETB")) return 3;
    return -1;
}

uint8_t ti_Open(const char *name, const char *mode) {
    assert(!active);
    int i = slot_of(name);
    assert(i >= 0);
    touched |= (uint8_t)(1u << i);
    if (*mode == 'w') {
        if (fail_open || (fail_open_slots & (1u << i))) return 0;
        vars[i].exists = true;
        vars[i].size = 0;
        ++writes;
        ops[i] |= OP_OPEN_W;
    } else {
        assert(!strcmp(mode, "r"));
        if (fail_lookup || (fail_ro_slots & (1u << i)) || !vars[i].exists) return 0;
        ops[i] |= OP_OPEN_R;
    }
    opened_write = *mode == 'w';
    return active = (uint8_t)(i + 1);
}

int ti_Close(uint8_t handle) {
    assert(handle && handle == active);
    ops[handle - 1] |= OP_CLOSE;
    active = 0; /* Every path releases the handle, failing or not. */
    /* Read closes and write closes are separate faults: a failing read
       close makes the slot's ordering uncertain; a failing write close
       happens after the record is already on the media. */
    uint8_t mask = opened_write ? fail_wclose_slots : fail_close_slots;
    return !(fail_close || (mask & (1u << (handle - 1))));
}

uint16_t ti_GetSize(uint8_t handle) {
    assert(handle && handle == active);
    if (handle == fail_size) return UINT16_MAX;
    return vars[handle - 1].size;
}

size_t ti_Read(void *dest, size_t size, size_t count, uint8_t handle) {
    assert(handle && handle == active);
    ops[handle - 1] |= OP_READ;
    if (fail_read || (fail_read_slots & (1u << (handle - 1)))) return 0;
    assert(size * count <= ti_GetSize(handle));
    memcpy(dest, vars[handle - 1].data, size * count);
    return count;
}

size_t ti_Write(const void *src, size_t size, size_t count, uint8_t handle) {
    assert(handle && handle == active);
    AppVar *a = &vars[handle - 1];
    assert(size * count <= sizeof a->data);
    ops[handle - 1] |= OP_WRITE;
    size_t n = size * count;
    if (write_len >= 0 && write_len < (int)n) n = (size_t)write_len;
    a->size = n >> short_write;
    memcpy(a->data, src, a->size);
    return a->size / size;
}

size_t os_MemChk(void **free_start) {
    *free_start = NULL;
    return low_ram ? 1 : 1024;
}

int os_ChkFindSym(uint8_t type, const char *name, void **entry, void **data) {
    assert(type == OS_TYPE_APPVAR && !entry && !data);
    int i = slot_of(name);
    assert(i >= 0);
    return vars[i].exists;
}

/* Recompute the archive record CRC (bytes 0..4, CRC-16/CCITT) in place. */
static void fix_crc(uint8_t slot) {
    AppVar *a = &vars[slot];
    uint16_t crc = 0xffff;
    for (uint8_t i = 0; i < 5; ++i) {
        crc ^= (uint16_t)a->data[i] << 8;
        for (uint8_t j = 0; j < 8; ++j)
            crc = (uint16_t)((crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0));
    }
    a->data[5] = (uint8_t)crc;
    a->data[6] = crc >> 8;
}

/* Handcraft a valid seven-byte archive record directly in a slot, for
   states the public API cannot produce (damaged pairs, wrap, ambiguity). */
static void put_record(uint8_t slot, uint8_t serial, uint8_t mask) {
    AppVar *a = &vars[slot];
    a->exists = true;
    a->size = 7;
    a->data[0] = 'S';
    a->data[1] = 'E';
    a->data[2] = 1;
    a->data[3] = serial;
    a->data[4] = mask & ARCHIVE_VALID_MASK;
    fix_crc(slot);
}

static void corrupt(uint8_t offset, uint8_t value) {
    /* Repair the checksum after changing a field: a checksum alone must
       not allow impossible coordinates, inventory, or quest states. */
    AppVar saved = vars[0];
    uint8_t *p = vars[0].data;
    p[offset] = value;
    uint16_t crc = 0xffff;
    for (int i = 0; i < 128; ++i) {
        int bit = (p[i / 8] >> (7 - i % 8)) & 1;
        crc = (crc << 1) ^ ((bit ^ (crc >> 15)) ? 0x1021 : 0);
    }
    p[16] = crc;
    p[17] = crc >> 8;
    assert(save_load(NULL) == DAMAGED);
    vars[0] = saved;
}

void test_save(void) {
    Player p, copy;
    new_game();
    assert(save_load(NULL) == MISSING);
    p = game.p;
    low_ram = true;
    assert(!save_write(&p) && !writes);
    low_ram = false;
    assert(save_write(&p));
    static const uint8_t initial[] = {
        'S', 'F', 1, 0, 0, 40, 80, 20, 2, 1, 0, 0, 0, 0, 0, 0, 0xc8, 0xbc
    };
    assert(vars[0].size == sizeof initial && !vars[1].exists);
    assert(!memcmp(vars[0].data, initial, sizeof initial));
    assert(save_write(&p) && writes == 1);
    assert(save_load(&copy) == READY && !memcmp(&p, &copy, sizeof p));
    for (int i = 0; i < 18; ++i) {
        vars[0].data[i] ^= 1;
        assert(save_load(&copy) == DAMAGED && !memcmp(&p, &copy, sizeof p));
        vars[0].data[i] ^= 1;
    }
    corrupt(0, 'Z'); corrupt(2, 2); corrupt(4, ROOM_COUNT); corrupt(5, 255);
    corrupt(6, 0); corrupt(7, 0); corrupt(7, 21); corrupt(8, 4); corrupt(9, 255);
    corrupt(10, BIT(GALE)); corrupt(11, 1); corrupt(12, 0x80); /* bare bit 7 without Echoes or Vesper */
    corrupt(13, DELIVERED); corrupt(14, 4); corrupt(15, LENS);
    vars[0].size--;
    assert(save_load(NULL) == DAMAGED);
    vars[0].size++;
    p.x = 136; p.y = 88; /* inside Pip */
    assert(!save_write(&p) && writes == 1);
    p = game.p;
    p.hp--;
    /* A transient failure must not make the only checkpoint look vacant
       to a writer. In particular, never truncate it before verification. */
    unsigned before = writes;
    fail_lookup = true;
    assert(!save_write(&p) && writes == before);
    fail_lookup = false;
    fail_read = true;
    assert(!save_write(&p) && writes == before);
    fail_read = false;
    fail_close = true;
    assert(!save_write(&p) && writes == before);
    fail_close = false;
    assert(save_load(&copy) == READY && copy.hp == 20);
    fail_open = true;
    assert(!save_write(&p));
    fail_open = false;
    short_write = true;
    assert(!save_write(&p));
    short_write = false;
    assert(save_load(&copy) == RECOVERED && copy.hp == 20);
    assert(save_write(&p));
    assert(save_load(&copy) == READY && copy.hp == 19);
    /* A failed size query on the newer slot isn't proof of corruption.
       Fall back for reading, but do not overwrite that slot. */
    before = writes;
    fail_size = 2;
    assert(save_load(&copy) == RECOVERED && copy.hp == 20);
    assert(!save_write(&copy) && writes == before);
    fail_size = 0;
    assert(save_load(&copy) == READY && copy.hp == 19);
    vars[1].data[8] ^= 0x80;
    assert(save_load(&copy) == RECOVERED && copy.hp == 20);
    /* Phase 18: two unreadable copies are I/O evidence, not damage —
       the status became IO_ERROR and the output stays untouched. */
    Player untouched = copy;
    fail_read = true;
    assert(save_load(&copy) == IO_ERROR && !memcmp(&copy, &untouched, sizeof copy));
    fail_read = false;
    fail_close = true;
    assert(save_load(&copy) == IO_ERROR && !memcmp(&copy, &untouched, sizeof copy));
    fail_close = false;
    /* Re-saving the recovered checkpoint repairs the broken backup. */
    assert(save_write(&copy));
    assert(save_load(&copy) == READY && copy.hp == 20);
    /* Exercise both directions through generation wrap. */
    for (int i = 0; i < 520; ++i) {
        p.hp = 1 + i % 20;
        assert(save_write(&p));
        assert(save_load(&copy) == READY && copy.hp == p.hp);
    }
    assert(!active);
    memset(vars, 0, sizeof vars);
    puts("ok: save round trips, damaged fields, interrupted writes, recovery, serial wrap");
}

/* Phase 12: Glass Shoal in the checkpoint record - the validator's
   new gates, the unchanged 18-byte format, and one-way compatibility:
   every record layout an 11.2 binary accepted still validates here,
   while a shoal record is exactly what old bounds reject. */
void shoal_save(void) {
    Player p, copy;
    static const uint8_t initial[] = {
        'S', 'F', 1, 0, 0, 40, 80, 20, 2, 1, 0, 0, 0, 0, 0, 0, 0xc8, 0xbc
    };
    memset(vars, 0, sizeof vars); /* a clean pair of slots */
    new_game();
    assert(save_load(NULL) == MISSING);
    p = game.p;

    /* The format never moved: same width, same version byte, same
       names, same fresh-game bytes. */
    assert(sizeof(Player) == 12 && sizeof initial == 18);
    assert(initial[2] == 1);
    assert(save_write(&p));
    assert(vars[0].size == sizeof initial && !memcmp(vars[0].data, initial, sizeof initial));

    /* A full six-keeper state at the shoal validates and round-trips. */
    p.cleared = ALL_KEEPERS;
    p.spared = 0;
    p.tune = 3;
    p.letter = DELIVERED;
    p.room = SHOAL;
    p.x = 104;
    p.y = 104;
    assert(save_write(&p));
    assert(save_load(&copy) == READY && !memcmp(&p, &copy, sizeof p));

    /* Keeper bits before Vesper are rejected, whether defeated or
       spared, on a progression-valid base. */
    p.room = BEACH;
    p.x = 40;
    p.y = 80;
    p.cleared = (uint8_t)(BRANCHES | BIT(CLACK) | BIT(GALE));
    p.spared = 0;
    assert(save_write(&p)); /* the base itself is legal */
    p.cleared = (uint8_t)(0x0f | BIT(MORROW));
    assert(!save_write(&p)); /* defeated before Vesper */
    p.spared = BIT(MORROW);
    assert(!save_write(&p)); /* spared before Vesper */
    p.cleared = (uint8_t)(0x0f | BIT(VESPER) | BIT(MORROW));
    assert(save_write(&p));
    assert(save_load(&copy) == READY && copy.spared == BIT(MORROW));
    p.cleared = (uint8_t)(0x0f | BIT(VESPER)); /* spared implies cleared */
    assert(!save_write(&p));
    p.cleared = (uint8_t)(0x0f | BIT(VESPER) | BIT(MORROW));
    p.spared = 0;

    /* The room gate: no landing before Vesper; beyond the table stays
       invalid; the sealed sentinel never validates (it never did -
       can_stand rejects it, so no old record ever contained it). */
    p.room = SHOAL;
    p.x = 104;
    p.y = 104;
    p.cleared = (uint8_t)(0x0f);
    assert(!save_write(&p)); /* no Vesper, no shoal checkpoint */
    p.cleared = (uint8_t)(0x0f | BIT(VESPER));
    assert(save_write(&p));
    p.room = ROOM_COUNT;
    assert(!save_write(&p));
    p.room = SEALED;
    assert(!save_write(&p));

    /* Keeper bits 6 and 7 stay outside every accepted record. */
    p.room = BEACH;
    p.x = 40;
    p.y = 80;
    p.cleared = (uint8_t)(ALL_KEEPERS | 0x40);
    p.spared = 0;
    assert(!save_write(&p));
    p.cleared = (uint8_t)(ALL_KEEPERS | 0x80);
    assert(!save_write(&p));
    p.cleared = ALL_KEEPERS;
    p.spared = (uint8_t)(ALL_KEEPERS | 0x40);
    assert(!save_write(&p));

    /* One-way compatibility with 11.2: every room that old binary
       accepted (0..6, in a fully 11.2-legal state - five story
       keepers, all caches and memories, delivered letter, three
       chimes) still validates and round-trips here. A shoal record
       could never exist on 11.2 (room 7 failed its bounds), so the
       new gates only reject states no old record contained - the
       downgrade claim is never reversed. */
    p.spared = STORY_KEEPERS;
    p.cleared = STORY_KEEPERS;
    p.progress = PROGRESS_FLAGS;
    p.tune = 3;
    p.letter = DELIVERED;
    static const uint8_t old_rooms[] = {BEACH, LOCKS, QUAY, WOOD, GROTTO, STAIR, CROWN};
    for (unsigned i = 0; i < sizeof old_rooms / sizeof old_rooms[0]; ++i) {
        p.room = old_rooms[i];
        bool stood = false;
        for (int yy = 8; yy <= 152 && !stood; yy += 2)
            for (int xx = 8; xx <= 248 && !stood; xx += 2)
                if (can_stand(p.room, xx, yy)) {
                    p.x = (uint8_t)xx;
                    p.y = (uint8_t)yy;
                    stood = true;
                }
        assert(stood);
        assert(save_write(&p));
        assert(save_load(&copy) == READY && copy.room == old_rooms[i]);
    }
    /* The facts old binaries relied on: Shoal is room 7, outside the
       11.2 table, and the 12.2 table gained exactly one entry. */
    assert(SHOAL == 7 && ROOM_COUNT == 8);

    assert(!active);
    memset(vars, 0, sizeof vars);
    puts("ok: shoal gates both directions, unchanged format, 11.2 rooms all valid");
}

/* Phase 13: the Glass Song on disk. Handcrafted 12.2-era records
   (bit 7 clear) load unchanged, the resonance flag round-trips with
   its Echo and Vesper prerequisites, Morrow stays optional, charm
   and room are never checked for the flag, and the downgrade stays
   one-way: a 12.2 validator mask (0x7f) excludes bit 7. */
void resonance_save(void) {
    static const uint8_t twelve_two[] = {
        'S', 'F', 1, 0,
        7, 104, 104, 32,     /* SHOAL, (104,104), the 12.2 maximum HP */
        2, 1,                /* stock */
        0x3f, 0x0f,          /* all six keepers, Morrow spared */
        0x7f,                /* caches + echoes, bit 7 clear */
        2, 3, 3              /* letter delivered, three chimes, Tideglass */
    };
    Player p, copy;
    int slot;
    uint8_t arch[2];
    uint16_t asize[2];
    memset(vars, 0, sizeof vars);
    new_game();

    /* The handcrafted 12.2 checkpoint loads byte-for-byte. */
    vars[0].exists = true;
    vars[0].size = sizeof twelve_two; /* header + payload, CRC added next */
    memcpy(vars[0].data, twelve_two, sizeof twelve_two);
    /* The array holds header plus payload (16 bytes); the CRC is
       appended in place to make the 18-byte record. */
    vars[0].size = 18;
    fix_save_crc(0);
    assert(save_load(&copy) == READY);
    assert(copy.progress == 0x7f && !(copy.progress & SHOAL_RESONANCE));
    assert(copy.room == SHOAL && copy.hp == 32 && copy.charm == TIDEGLASS);
    assert(copy.cleared == 0x3f && copy.spared == 0x0f);

    /* This binary rewrites the same 12 payload bytes: 13.2 adds no
       field and no encoding difference when bit 7 is clear (only the
       serial and its CRC move, as they always did on every write). */
    p = copy;
    assert(save_write(&p));
    slot = vars[0].exists && vars[1].exists &&
           (uint8_t)(vars[1].data[3] - vars[0].data[3]) < 128 ? 1 : 0;
    assert(vars[slot].exists && vars[slot].size == 18);
    assert(vars[slot].data[2] == 1);
    assert(!memcmp(vars[slot].data + 4, twelve_two + 4, 12));

    /* Resonance round-trips: bit 7 with all three Echoes and Vesper. */
    p.progress = 0xff;
    assert(save_write(&p));
    slot = (uint8_t)(vars[1].data[3] - vars[0].data[3]) < 128 ? 1 : 0;
    assert(vars[slot].data[12] == 0xff);
    assert(save_load(&copy) == READY && copy.progress == 0xff);

    /* Read side: bit 7 without one Echo is rejected after CRC repair. */
    memset(vars, 0, sizeof vars);
    p.progress = 0xff;
    assert(save_write(&p)); /* both slots missing: slot 0 */
    vars[0].data[12] = (uint8_t)(0xff & ~MEMORY_DAWN);
    fix_save_crc(0);
    assert(save_load(&copy) == DAMAGED);

    /* Read side: bit 7 without Vesper is rejected. A legal
       story-keeper base (bit 7 clear) loads first; then strip Vesper
       and set the flag - the resonance gate is the only one that can
       fire (no Morrow bit is set). */
    memset(vars, 0, sizeof vars);
    new_game();
    p.room = BEACH;
    p.x = 40;
    p.y = 80;
    p.hp = 20;
    p.cleared = STORY_KEEPERS;
    p.spared = 0;
    p.progress = 0x7f;
    p.letter = DELIVERED;
    p.tune = 3;
    p.charm = TIDEGLASS;
    assert(save_write(&p));
    assert(save_load(&copy) == READY);
    vars[0].data[10] = (uint8_t)(STORY_KEEPERS & ~BIT(VESPER));
    vars[0].data[12] = (uint8_t)(0x7f | SHOAL_RESONANCE);
    fix_save_crc(0);
    assert(save_load(&copy) == DAMAGED);
    /* Write side: the same state fails its gate. */
    p.cleared = (uint8_t)(STORY_KEEPERS & ~BIT(VESPER));
    p.progress = 0xff;
    assert(!save_write(&p));

    /* Morrow optional for resonance: unresolved, defeated, spared. */
    for (uint8_t m = 0; m < 3; ++m) {
        memset(vars, 0, sizeof vars);
        new_game();
        p.room = SHOAL;
        p.x = 104;
        p.y = 104;
        p.hp = 20;
        p.cleared = STORY_KEEPERS;
        p.spared = 0;
        if (m) {
            p.cleared = ALL_KEEPERS;
            p.spared = m == 2 ? BIT(MORROW) : 0;
        }
        p.progress = 0xff;
        p.letter = DELIVERED;
        p.tune = 3;
        p.charm = TIDEGLASS;
        assert(save_write(&p));
        assert(save_load(&copy) == READY);
        assert(copy.progress & SHOAL_RESONANCE);
    }

    /* Charm and room are never checked for the flag: Tideglass off,
       saved outside the Shoal. */
    memset(vars, 0, sizeof vars);
    new_game();
    p.room = CROWN;
    p.x = 72;  /* the dry centre landing, tile (4,5) */
    p.y = 88;
    p.hp = 20;
    p.cleared = STORY_KEEPERS;
    p.spared = 0;
    p.progress = 0xff;
    p.charm = NONE;
    assert(save_write(&p));
    assert(save_load(&copy) == READY);
    assert(copy.charm == NONE && (copy.progress & SHOAL_RESONANCE));

    /* Invalid bits and every older invalid combination stay rejected. */
    new_game();
    p.room = BEACH;
    p.x = 40;
    p.y = 80;
    p.hp = 20;
    p.cleared = (uint8_t)(ALL_KEEPERS | 0x40);
    p.spared = 0;
    p.progress = 0x7f;
    assert(!save_write(&p));
    p.cleared = ALL_KEEPERS;
    p.spared = (uint8_t)(ALL_KEEPERS | 0x80);
    assert(!save_write(&p));
    p.spared = 0;
    p.room = SEALED;
    p.progress = 0xff;
    assert(!save_write(&p));
    p.room = BEACH;
    p.hp = 0;
    assert(!save_write(&p));
    p.hp = 20;

    /* The 12.2 validator really did exclude the flag: with its
       0x7f mask, every bit-7 record this build writes is rejected,
       while all eleven older bits pass both ways. */
    assert((0xff & ~0x7f) == SHOAL_RESONANCE);
    assert((0x7f & SHOAL_RESONANCE) == 0);
    assert((0x7f & ~0xff) == 0);

    /* Format facts, and the ending archive stays out of every
       checkpoint write (SFCETA/B slots untouched). */
    assert(sizeof(Player) == 12 && sizeof twelve_two == 16 && twelve_two[2] == 1);
    arch[0] = vars[2].exists;
    arch[1] = vars[3].exists;
    asize[0] = vars[2].size;
    asize[1] = vars[3].size;
    p.cleared = STORY_KEEPERS;
    p.progress = 0xff;
    assert(save_write(&p));
    assert(vars[2].exists == arch[0] && vars[3].exists == arch[1]);
    assert(vars[2].size == asize[0] && vars[3].size == asize[1]);

    memset(vars, 0, sizeof vars);
    puts("ok: 12.2 fixture loads unchanged, bit7 gates both directions, Morrow optional, archive untouched");
}

/* The ending archive: two independent AppVars, seven-byte records with
   verified writes, and every failure mode failing closed without ever
   touching the twelve-byte Player checkpoint. */
void test_archive(void) {
    uint8_t mask = 0;
    unsigned before;
    static const uint8_t all = BIT(CHORUS) | BIT(ECHO) | BIT(SILENCE) | BIT(WATCH);

    /* The save format is untouched: same width, and test_save already
       pins the on-disk version byte to 1 in its initial record. */
    assert(sizeof(Player) == 12);

    /* Missing: no archive at all, not a damaged or failed one. */
    assert(archive_load(&mask) == ARCHIVE_MISSING && mask == 0);

    /* An existing but empty copy is damaged, and a damaged archive is
       never silently replaced or reset. */
    vars[2].exists = true;
    before = writes;
    assert(archive_load(&mask) == ARCHIVE_DAMAGED && mask == 0);
    mask = 0x5a;
    assert(!archive_record(CHORUS, &mask) && writes == before && mask == 0x5a);
    memset(&vars[2], 0, sizeof vars[2]);
    assert(archive_load(&mask) == ARCHIVE_MISSING);

    /* First record: one seven-byte copy with magic and version. */
    assert(archive_record(CHORUS, &mask) && mask == BIT(CHORUS));
    assert(vars[2].exists && !vars[3].exists && vars[2].size == 7);
    assert(vars[2].data[0] == 'S' && vars[2].data[1] == 'E' && vars[2].data[2] == 1);
    assert(archive_load(&mask) == ARCHIVE_RECOVERED && mask == BIT(CHORUS));

    /* Second record alternates to the other copy with serial 1. */
    assert(archive_record(ECHO, &mask) && mask == (BIT(CHORUS) | BIT(ECHO)));
    assert(vars[2].exists && vars[3].exists && vars[3].size == 7);
    assert(vars[3].data[3] == 1);
    assert(archive_load(&mask) == ARCHIVE_READY && mask == (BIT(CHORUS) | BIT(ECHO)));

    /* Already recorded: idempotent, no write. An invalid ending id
       never reaches storage; ids 0..5 all belong to an ending since
       Phase 11 (5 is DAYBREAK), so ENDING_COUNT is the first rejected
       id. */
    before = writes;
    assert(archive_record(CHORUS, &mask) && mask == (BIT(CHORUS) | BIT(ECHO)));
    assert(!archive_record(ENDING_COUNT, &mask) && writes == before);
    assert(!archive_record((uint8_t)(ENDING_COUNT + 1), &mask) && writes == before);

    /* Cross-corruption independence: the older copy still reads after
       the newer one is damaged (the surviving mask is its own truth),
       and the next record repairs the damaged copy. */
    vars[3].data[4] ^= 1;
    assert(archive_load(&mask) == ARCHIVE_RECOVERED && mask == BIT(CHORUS));
    assert(archive_record(SILENCE, &mask) &&
           mask == (BIT(CHORUS) | BIT(SILENCE)));
    assert(vars[3].size == 7 && archive_load(&mask) == ARCHIVE_READY &&
           mask == (BIT(CHORUS) | BIT(SILENCE)));

    /* One valid copy with the other absent: recover, then the next
       records repair the absent copy and restore the full mask. */
    memset(&vars[2], 0, sizeof vars[2]);
    assert(archive_load(&mask) == ARCHIVE_RECOVERED &&
           mask == (BIT(CHORUS) | BIT(SILENCE)));
    assert(archive_record(ECHO, &mask) &&
           mask == (BIT(CHORUS) | BIT(ECHO) | BIT(SILENCE)));
    assert(vars[2].exists && vars[2].data[3] == 2);
    assert(archive_record(WATCH, &mask) && mask == all);
    assert(vars[3].exists && archive_load(&mask) == ARCHIVE_READY && mask == all);

    /* One valid and one damaged: the damaged copy is the write target. */
    memset(vars, 0, sizeof vars);
    put_record(2, 5, BIT(CHORUS) | BIT(ECHO));
    put_record(3, 6, BIT(CHORUS));
    vars[3].data[0] = 'X';
    assert(archive_load(&mask) == ARCHIVE_RECOVERED &&
           mask == (BIT(CHORUS) | BIT(ECHO)));
    assert(archive_record(SILENCE, &mask) &&
           mask == (BIT(CHORUS) | BIT(ECHO) | BIT(SILENCE)));
    assert(vars[3].data[3] == 6 && archive_load(&mask) == ARCHIVE_READY);

    /* Two damaged copies: fail closed. No write, no reset, and not
       even an already-unlocked id reports success. */
    memset(vars, 0, sizeof vars);
    put_record(2, 0, BIT(CHORUS));
    put_record(3, 1, BIT(ECHO));
    vars[2].data[1] = 'X';
    vars[3].data[1] = 'X';
    before = writes;
    assert(archive_load(&mask) == ARCHIVE_DAMAGED && mask == 0);
    mask = 0x5a;
    assert(!archive_record(SILENCE, &mask) && writes == before && mask == 0x5a);
    assert(!archive_record(CHORUS, &mask) && writes == before && mask == 0x5a);

    /* Record field validation: length, magic, version, unsupported
       mask bits and checksum each fail the read. */
    memset(vars, 0, sizeof vars);
    put_record(2, 0, BIT(CHORUS));
    vars[2].size = 6;
    assert(archive_load(&mask) == ARCHIVE_DAMAGED && mask == 0);
    vars[2].size = 7;
    vars[2].data[0] = 'X';
    fix_crc(2);
    assert(archive_load(&mask) == ARCHIVE_DAMAGED);
    vars[2].data[0] = 'S';
    vars[2].data[2] = 2;
    fix_crc(2);
    assert(archive_load(&mask) == ARCHIVE_DAMAGED);
    vars[2].data[2] = 1;
    vars[2].data[4] = 0x80; /* bit 7: still reserved after Phase 14 */
    fix_crc(2);
    assert(archive_load(&mask) == ARCHIVE_DAMAGED);
    /* Phase 14: bit 6 alone is the TIDELIGHT bit and loads like any
       other valid ending mask. */
    vars[2].data[4] = 0x40;
    fix_crc(2);
    assert(archive_load(&mask) == ARCHIVE_RECOVERED && mask == 0x40);
    /* Phase 11: bit 5 is DAYBREAK, so a pre-11.2 mask of 0x1f loads
       unchanged — old records stay readable. */
    vars[2].data[4] = 0x1f;
    fix_crc(2);
    assert(archive_load(&mask) == ARCHIVE_RECOVERED && mask == 0x1f);
    vars[2].data[4] = BIT(CHORUS);
    fix_crc(2);
    assert(archive_load(&mask) == ARCHIVE_RECOVERED && mask == BIT(CHORUS));
    vars[2].data[5] ^= 1;
    assert(archive_load(&mask) == ARCHIVE_DAMAGED);

    /* Sequence wrap 255 -> 0 picks the newer copy. */
    memset(vars, 0, sizeof vars);
    put_record(2, 255, BIT(CHORUS));
    assert(archive_record(ECHO, &mask) && mask == (BIT(CHORUS) | BIT(ECHO)));
    assert(vars[3].exists && vars[3].data[3] == 0);
    assert(archive_load(&mask) == ARCHIVE_READY && mask == (BIT(CHORUS) | BIT(ECHO)));

    /* Ambiguous ordering (equal serials with different masks, or half
       the serial space apart): report I/O error with the union of both
       masks and refuse to write. */
    memset(vars, 0, sizeof vars);
    put_record(2, 4, BIT(CHORUS));
    put_record(3, 4, BIT(ECHO));
    before = writes;
    mask = 0;
    assert(archive_load(&mask) == ARCHIVE_IO_ERROR &&
           mask == (BIT(CHORUS) | BIT(ECHO)));
    mask = 0x5a;
    assert(!archive_record(SILENCE, &mask) && writes == before && mask == 0x5a);
    memset(vars, 0, sizeof vars);
    put_record(2, 0, BIT(CHORUS));
    put_record(3, 128, BIT(ECHO));
    assert(archive_load(&mask) == ARCHIVE_IO_ERROR &&
           mask == (BIT(CHORUS) | BIT(ECHO)));
    mask = 0x5a;
    assert(!archive_record(WATCH, &mask) && writes == before && mask == 0x5a);

    /* Uncertain reads are I/O errors, never "missing", and a failed
       write never marks success in the caller's mask. */
    memset(vars, 0, sizeof vars);
    put_record(2, 0, BIT(CHORUS));
    fail_read = true;
    mask = 0x5a;
    assert(archive_load(&mask) == ARCHIVE_IO_ERROR && mask == 0);
    mask = 0x5a;
    assert(!archive_record(ECHO, &mask) && mask == 0x5a);
    fail_read = false;
    fail_size = 3; /* handle of SFCETA */
    assert(archive_load(&mask) == ARCHIVE_IO_ERROR && mask == 0);
    fail_size = 0;
    before = writes;
    fail_open = true;
    mask = 0x5a;
    assert(!archive_record(ECHO, &mask) && writes == before && mask == 0x5a);
    fail_open = false;
    short_write = true;
    mask = 0x5a;
    assert(!archive_record(ECHO, &mask) && mask == 0x5a);
    short_write = false;
    /* The short copy is junk: the intact record still reads. */
    assert(archive_load(&mask) == ARCHIVE_RECOVERED && mask == BIT(CHORUS));
    memset(vars, 0, sizeof vars);
    put_record(2, 0, BIT(CHORUS));
    before = writes;
    fail_close = true;
    mask = 0x5a;
    assert(!archive_record(ECHO, &mask) && writes == before && mask == 0x5a);
    fail_close = false;
    assert(archive_load(&mask) == ARCHIVE_RECOVERED); /* storage is fine */
    memset(vars, 0, sizeof vars);
    put_record(2, 0, BIT(CHORUS));
    before = writes;
    low_ram = true;
    mask = 0x5a;
    assert(!archive_record(ECHO, &mask) && writes == before && mask == 0x5a);
    low_ram = false;

    /* The archive survives reinitialisation, a new game, a checkpoint
       write and a checkpoint load; none of them reset it. */
    memset(vars, 0, sizeof vars);
    put_record(2, 0, all);
    put_record(3, 1, all);
    game_init();
    assert(game.archive_mask == 0); /* init alone reads nothing */
    assert(archive_load(&mask) == ARCHIVE_READY && mask == all);
    new_game();
    Player fresh = game.p;
    assert(save_write(&game.p));
    Player loaded;
    assert(save_load(&loaded) == READY && !memcmp(&fresh, &loaded, sizeof loaded));
    assert(archive_load(&mask) == ARCHIVE_READY && mask == all);

    /* An archive write failure never damages the player checkpoint. */
    memset(&vars[2], 0, sizeof vars[2]);
    memset(&vars[3], 0, sizeof vars[3]);
    put_record(2, 0, BIT(CHORUS));
    assert(save_write(&game.p));
    before = writes;
    fail_open = true;
    mask = 0x5a;
    assert(!archive_record(ECHO, &mask) && writes == before && mask == 0x5a);
    fail_open = false;
    assert(save_load(&loaded) == READY && !memcmp(&loaded, &game.p, sizeof loaded));
    assert(save_write(&game.p));
    assert(archive_load(&mask) == ARCHIVE_RECOVERED && mask == BIT(CHORUS));

    memset(vars, 0, sizeof vars);
    game_init();
    puts("ok: archive integrity, recovery, fail-closed errors, wrap, ambiguity, Player independence");
}

/* Recompute a checkpoint CRC (bytes 0..15) in place, for handcrafted
   records that prove old bytes still load. */
static void fix_save_crc(uint8_t slot) {
    AppVar *a = &vars[slot];
    uint16_t crc = 0xffff;
    for (uint8_t i = 0; i < 16; ++i) {
        crc ^= (uint16_t)a->data[i] << 8;
        for (uint8_t j = 0; j < 8; ++j)
            crc = (uint16_t)((crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0));
    }
    a->data[16] = (uint8_t)crc;
    a->data[17] = crc >> 8;
}

/* Phase 8: the progress byte keeps offset 8 and the record stays 18
   bytes with format 1. Old 1.0-7.2 checkpoints (cache bits only) load
   unchanged and all eight memory combinations round-trip. Phase 13:
   bit 7 is the Glass Song resonance, so PROGRESS_FLAGS is all eight
   bits; a bare bit 7 (no Echoes, no Vesper) still never validates. */
void test_progress(void) {
    Player p, loaded;
    static const uint8_t mbits[3] = {MEMORY_KEEL, MEMORY_LANTERN, MEMORY_DAWN};

    /* The layout contract, pinned at runtime next to save.c's
       _Static_assert: every field keeps its original offset. */
    assert(sizeof(Player) == 12);
    assert(offsetof(Player, room) == 0 && offsetof(Player, x) == 1 &&
           offsetof(Player, y) == 2 && offsetof(Player, hp) == 3 &&
           offsetof(Player, stock) == 4 && offsetof(Player, cleared) == 6 &&
           offsetof(Player, spared) == 7 && offsetof(Player, progress) == 8 &&
           offsetof(Player, letter) == 9 && offsetof(Player, tune) == 10 &&
           offsetof(Player, charm) == 11);

    /* The exact fresh-game record a 7.2 binary wrote, byte for byte:
       same magic, format, length and CRC, loads unchanged. */
    memset(vars, 0, sizeof vars);
    static const uint8_t phase7[] = {
        'S', 'F', 1, 0, 0, 40, 80, 20, 2, 1, 0, 0, 0, 0, 0, 0, 0xc8, 0xbc
    };
    vars[0].exists = true;
    vars[0].size = sizeof phase7;
    memcpy(vars[0].data, phase7, sizeof phase7);
    assert(save_load(&loaded) == READY && loaded.progress == 0);

    /* An old record that carries cache bits only is still valid; the
       new validator accepts it without any migration. */
    vars[0].data[12] = BIT(BEACH) | BIT(LOCKS);
    fix_save_crc(0);
    assert(save_load(&loaded) == READY &&
           loaded.progress == (BIT(BEACH) | BIT(LOCKS)));

    /* All eight memory combinations write and read back byte for byte. */
    new_game();
    p = game.p;
    for (uint8_t m = 0; m < 8; ++m) {
        p.progress = 0;
        for (uint8_t i = 0; i < 3; ++i)
            if (m & (1u << i)) p.progress |= mbits[i];
        assert(save_write(&p));
        memset(&loaded, 0xaa, sizeof loaded);
        assert(save_load(&loaded) == READY && !memcmp(&p, &loaded, sizeof p));
    }

    /* A fully progressed player with every valid progress bit (0..7)
       round-trips too: caches, echoes and resonance together. */
    p.room = CROWN;
    p.x = 56; /* dry floor between the west water and the crystals */
    p.y = 80;
    p.cleared = ALL_KEEPERS;
    p.spared = ALL_KEEPERS;
    p.tune = 3; /* Briar cleared implies the three chimes (story rule) */
    p.progress = PROGRESS_FLAGS;
    assert(p.progress == 0xff); /* Phase 13: all eight bits valid */
    assert(save_write(&p));
    assert(save_load(&loaded) == READY && loaded.progress == 0xff);

    /* A bare bit 7 without Echoes or Vesper is rejected on write and
       on read, and a refused write never reaches storage. */
    unsigned before = writes;
    p.progress = 0x80;
    assert(!save_write(&p) && writes == before);
    memset(vars, 0, sizeof vars);
    memcpy(vars[0].data, phase7, sizeof phase7);
    vars[0].exists = true;
    vars[0].size = sizeof phase7;
    vars[0].data[12] = 0x80;
    fix_save_crc(0);
    assert(save_load(&loaded) == DAMAGED);
    vars[0].data[12] = 0x80 | PROGRESS_FLAGS;
    fix_save_crc(0);
    assert(save_load(&loaded) == DAMAGED);

    /* The AppVar names and record shape are untouched: only the two
       checkpoint slots are ever opened by the save code (the fake
       asserts on any other name). */
    memset(vars, 0, sizeof vars);
    new_game();
    assert(save_write(&game.p));
    assert(vars[0].size == 18 && !vars[1].exists);
    assert(vars[0].data[0] == 'S' && vars[0].data[1] == 'F' &&
           vars[0].data[2] == 1);

    memset(vars, 0, sizeof vars);
    game_init();
    puts("ok: progress offset 8, old checkpoints, eight echo round-trips, reserved bit");
}

/* Phase 8: the fifth archive bit, grown again in Phase 11 to the
   sixth (DAYBREAK) and in Phase 14 to the seventh (TIDELIGHT). Format
   and record stay exactly seven bytes; only the valid mask grows:
   0x0f -> 0x1f -> 0x3f -> 0x7f. */
void test_fifth(void) {
    uint8_t mask = 0;
    unsigned before;
    static const uint8_t bad_bits[2] = {0x80, 0xc0};

    /* All seven ids write and read back through the real API. */
    memset(vars, 0, sizeof vars);
    for (uint8_t id = 0; id < ENDING_COUNT; ++id) {
        assert(archive_record(id, &mask));
        assert(mask & BIT(id));
        assert(vars[2].size == 7 || vars[3].size == 7);
    }
    assert(mask == ARCHIVE_VALID_MASK);
    assert(archive_load(&mask) == ARCHIVE_READY && mask == ARCHIVE_VALID_MASK);

    /* A four-ending 7.2 record stays valid without migration. */
    memset(vars, 0, sizeof vars);
    put_record(2, 7, 0x0f);
    assert(archive_load(&mask) == ARCHIVE_RECOVERED && mask == 0x0f);

    /* Bit 4 alone is a valid REMEMBRANCE record; bit 5 alone is a
       valid DAYBREAK record (a 10.2 mask of 0x1f loads unchanged). */
    memset(vars, 0, sizeof vars);
    put_record(2, 0, BIT(REMEMBRANCE));
    assert(archive_load(&mask) == ARCHIVE_RECOVERED && mask == BIT(REMEMBRANCE));
    memset(vars, 0, sizeof vars);
    put_record(2, 0, BIT(DAYBREAK));
    assert(archive_load(&mask) == ARCHIVE_RECOVERED && mask == BIT(DAYBREAK));

    /* Phase 14: bit 6 alone is TIDELIGHT and loads like any valid
       mask; bit 7 - alone or paired with bit 6 - stays invalid. */
    memset(vars, 0, sizeof vars);
    put_record(2, 0, 0x40);
    assert(archive_load(&mask) == ARCHIVE_RECOVERED && mask == 0x40);
    for (uint8_t i = 0; i < 2; ++i) {
        memset(vars, 0, sizeof vars);
        put_record(2, 0, BIT(CHORUS));
        vars[2].data[4] = bad_bits[i];
        fix_crc(2);
        assert(archive_load(&mask) == ARCHIVE_DAMAGED && mask == 0);
    }

    /* Id ENDING_COUNT and above never reach storage (Phase 11: id 5
       is DAYBREAK and Phase 14: id 6 is TIDELIGHT; both belong to
       endings, so ENDING_COUNT is the first rejected id). */
    memset(vars, 0, sizeof vars);
    put_record(2, 0, BIT(CHORUS));
    before = writes;
    mask = 0x5a;
    assert(!archive_record(ENDING_COUNT, &mask) && writes == before && mask == 0x5a);
    assert(!archive_record(UINT8_MAX, &mask) && writes == before && mask == 0x5a);

    /* A failed REMEMBRANCE write reports failure, touches no mask and
       no storage; the next attempt (the DEL retry) succeeds. */
    fail_open = true;
    assert(!archive_record(REMEMBRANCE, &mask) && writes == before && mask == 0x5a);
    fail_open = false;
    assert(archive_record(REMEMBRANCE, &mask) &&
           mask == (BIT(CHORUS) | BIT(REMEMBRANCE)));
    assert(archive_load(&mask) == ARCHIVE_READY &&
           mask == (BIT(CHORUS) | BIT(REMEMBRANCE)));

    memset(vars, 0, sizeof vars);
    game_init();
    puts("ok: fifth and sixth archive bits, four-bit records, reserved bits, id bounds, failed write");
}

/* Phase 10: the fourth charm crosses the save boundary with no new
   field. Value 3 loads only beside all three Echoes, old 0-2 records
   are untouched, anything above 3 is refused on read and on write, and
   the ending archive is never one of the bytes a charm can move. */
void test_charm_save(void) {
    static const uint8_t phase7[] = {
        'S', 'F', 1, 0, 0, 40, 80, 20, 2, 1, 0, 0, 0, 0, 0, 0, 0xc8, 0xbc
    };
    static const uint8_t mbits[3] = {MEMORY_KEEL, MEMORY_LANTERN, MEMORY_DAWN};
    static const uint8_t bad[] = {CHARM_COUNT, CHARM_COUNT + 1, UINT8_MAX};
    Player loaded;
    unsigned before;

    /* Charm stays byte 11 of the 12-byte Player in an 18-byte record. */
    assert(sizeof(Player) == 12 && offsetof(Player, charm) == 11);
    /* Record map: payload at 4, so cleared is data[10], progress 12,
       letter 13 and charm 15. */

    memset(vars, 0, sizeof vars);
    vars[0].exists = true;
    vars[0].size = sizeof phase7;
    memcpy(vars[0].data, phase7, sizeof phase7);
    assert(save_load(&loaded) == READY && loaded.charm == NONE);

    /* Old SHELL record: letter delivered with Clack already cleared. */
    vars[0].data[10] = BIT(CLACK);
    vars[0].data[13] = DELIVERED;
    vars[0].data[15] = SHELL;
    fix_save_crc(0);
    assert(save_load(&loaded) == READY && loaded.charm == SHELL);

    /* Old LENS record: the Grotto cache with Clack already cleared. */
    memcpy(vars[0].data, phase7, sizeof phase7);
    vars[0].data[10] = BIT(CLACK);
    vars[0].data[12] = BIT(GROTTO);
    vars[0].data[15] = LENS;
    fix_save_crc(0);
    assert(save_load(&loaded) == READY && loaded.charm == LENS);

    /* TIDEGLASS loads only when all three Echoes are present. */
    memcpy(vars[0].data, phase7, sizeof phase7);
    vars[0].data[12] = MEMORY_FLAGS;
    vars[0].data[15] = TIDEGLASS;
    fix_save_crc(0);
    assert(save_load(&loaded) == READY && loaded.charm == TIDEGLASS);
    for (uint8_t i = 0; i < 3; ++i) {
        vars[0].data[12] = (uint8_t)(MEMORY_FLAGS & ~mbits[i]);
        fix_save_crc(0);
        assert(save_load(&loaded) == DAMAGED);
    }

    /* Ids above 3 are rejected even with every progress bit set. */
    for (uint8_t i = 0; i < sizeof bad; ++i) {
        vars[0].data[12] = MEMORY_FLAGS;
        vars[0].data[15] = bad[i];
        fix_save_crc(0);
        assert(save_load(&loaded) == DAMAGED);
    }

    /* A real Tideglass checkpoint round-trips byte for byte. */
    memset(vars, 0, sizeof vars);
    new_game();
    game.p.progress = MEMORY_FLAGS;
    game.p.charm = TIDEGLASS;
    before = writes;
    assert(save_write(&game.p));
    assert(writes == before + 1 && vars[0].size == 18 &&
           vars[0].data[0] == 'S' && vars[0].data[2] == 1);
    memset(&loaded, 0xaa, sizeof loaded);
    assert(save_load(&loaded) == READY && !memcmp(&game.p, &loaded, sizeof loaded));

    /* Missing one Echo, or an id above 3, refuses the write and never
       reaches storage. */
    game.p.progress = (uint8_t)(MEMORY_FLAGS & ~MEMORY_DAWN);
    assert(!save_write(&game.p) && writes == before + 1);
    game.p.progress = MEMORY_FLAGS;
    game.p.charm = CHARM_COUNT;
    assert(!save_write(&game.p) && writes == before + 1);

    /* The ending archive keeps its bytes through every charm save. */
    memset(vars, 0, sizeof vars);
    vars[2].exists = vars[3].exists = true;
    vars[2].size = vars[3].size = 7;
    memcpy(vars[2].data, "S,E,1,7", 7);
    memcpy(vars[3].data, "S,E,1,7", 7);
    new_game();
    game.p.progress = MEMORY_FLAGS;
    game.p.charm = TIDEGLASS;
    assert(save_write(&game.p));
    assert(vars[2].size == 7 && vars[3].size == 7 &&
           !memcmp(vars[2].data, "S,E,1,7", 7) &&
           !memcmp(vars[3].data, "S,E,1,7", 7));

    memset(vars, 0, sizeof vars);
    game_init();
    puts("ok: old charm records, Tideglass round-trip, missing-Echo and id rejection, archive untouched");
}

/* Phase 11: the sixth archive bit through the real storage API, grown
   again in Phase 14 to the seventh (TIDELIGHT). All seven ids record
   into the same seven-byte format, old masks load unchanged, ids at or
   above ENDING_COUNT never write, a failed Daybreak write sets no bit,
   and wrap, backup, ambiguity and the checkpoint stay exactly as they
   were. */
void test_daybreak(void) {
    uint8_t mask = 0;
    unsigned before;
    Player loaded;
    static const uint8_t bad[2] = {0x80, 0xc0};

    /* All seven ids record; the final mask is exactly 0x7f. */
    memset(vars, 0, sizeof vars);
    for (uint8_t id = 0; id < ENDING_COUNT; ++id) {
        assert(archive_record(id, &mask));
        assert(mask & BIT(id));
    }
    assert(mask == 0x7f && mask == ARCHIVE_VALID_MASK);
    assert(archive_load(&mask) == ARCHIVE_READY && (mask & BIT(DAYBREAK)));
    assert(mask & BIT(TIDELIGHT));
    /* Idempotent: Daybreak and Tidelight are already recorded, so no
       write. */
    before = writes;
    assert(archive_record(DAYBREAK, &mask) && writes == before);
    assert(archive_record(TIDELIGHT, &mask) && writes == before);

    /* Old masks load unchanged: 10.2's five-bit record and 7.2's
       four-bit record, with no migration. */
    memset(vars, 0, sizeof vars);
    put_record(2, 9, 0x1f);
    put_record(3, 10, 0x1f);
    assert(archive_load(&mask) == ARCHIVE_READY && mask == 0x1f);
    memset(vars, 0, sizeof vars);
    put_record(2, 9, 0x0f);
    assert(archive_load(&mask) == ARCHIVE_RECOVERED && mask == 0x0f);

    /* Phase 14: bit 6 alone is TIDELIGHT and loads; bits 7 and 6+7
       - alone or together - stay invalid on read. */
    memset(vars, 0, sizeof vars);
    put_record(2, 0, 0x40);
    assert(archive_load(&mask) == ARCHIVE_RECOVERED && mask == 0x40);
    for (uint8_t i = 0; i < 2; ++i) {
        memset(vars, 0, sizeof vars);
        put_record(2, 0, BIT(CHORUS));
        vars[2].data[4] = bad[i];
        fix_crc(2);
        assert(archive_load(&mask) == ARCHIVE_DAMAGED && mask == 0);
    }

    /* Ids at or above ENDING_COUNT never reach storage. */
    memset(vars, 0, sizeof vars);
    put_record(2, 0, BIT(CHORUS));
    before = writes;
    mask = 0x5a;
    assert(!archive_record(ENDING_COUNT, &mask) && writes == before && mask == 0x5a);
    assert(!archive_record((uint8_t)(ENDING_COUNT + 2), &mask) &&
           writes == before && mask == 0x5a);

    /* A failed Daybreak write sets no bit and touches no storage; the
       retry (the ending screen's DEL) succeeds. */
    memset(vars, 0, sizeof vars);
    put_record(2, 0, BIT(REMEMBRANCE));
    mask = BIT(REMEMBRANCE);
    before = writes;
    fail_open = true;
    assert(!archive_record(DAYBREAK, &mask) && writes == before &&
           !(mask & BIT(DAYBREAK)));
    fail_open = false;
    assert(archive_record(DAYBREAK, &mask) && (mask & BIT(DAYBREAK)));
    assert(archive_load(&mask) == ARCHIVE_READY &&
           mask == (BIT(REMEMBRANCE) | BIT(DAYBREAK)));

    /* Sequence wrap with Daybreak in play: serial 255 -> 0 picks the
       newer copy. */
    memset(vars, 0, sizeof vars);
    put_record(2, 255, BIT(DAYBREAK));
    mask = BIT(DAYBREAK);
    assert(archive_record(CHORUS, &mask));
    assert(vars[3].exists && vars[3].data[3] == 0);
    assert(archive_load(&mask) == ARCHIVE_READY &&
           mask == (BIT(DAYBREAK) | BIT(CHORUS)));

    /* Ambiguous ordering still fails closed with the union of both
       masks, Daybreak bit included, and refuses to write. */
    memset(vars, 0, sizeof vars);
    put_record(2, 4, BIT(DAYBREAK));
    put_record(3, 4, BIT(CHORUS));
    before = writes;
    mask = 0;
    assert(archive_load(&mask) == ARCHIVE_IO_ERROR &&
           mask == (BIT(DAYBREAK) | BIT(CHORUS)));
    mask = 0x5a;
    assert(!archive_record(SILENCE, &mask) && writes == before && mask == 0x5a);

    /* Backup recovery keeps the Daybreak bit: one damaged copy leaves
       the other record as the truth. */
    memset(vars, 0, sizeof vars);
    put_record(2, 0, BIT(DAYBREAK));
    put_record(3, 1, BIT(DAYBREAK));
    assert(archive_load(&mask) == ARCHIVE_READY && mask == BIT(DAYBREAK));
    vars[3].data[4] ^= 1;
    assert(archive_load(&mask) == ARCHIVE_RECOVERED && mask == BIT(DAYBREAK));

    /* The archive and the checkpoint never share state: a charm-era
       save round-trip leaves the mask byte-for-byte alone. */
    memset(vars, 0, sizeof vars);
    mask = BIT(DAYBREAK);
    new_game();
    game.p.progress |= MEMORY_FLAGS; /* Tideglass needs its three Echoes */
    game.p.charm = TIDEGLASS;
    assert(save_write(&game.p));
    assert(mask == BIT(DAYBREAK));
    assert(save_load(&loaded) == READY && loaded.charm == TIDEGLASS);
    assert(mask == BIT(DAYBREAK));

    memset(vars, 0, sizeof vars);
    game_init();
    puts("ok: six-bit archive, old masks, reserved bits, id bounds, failed Daybreak write, wrap, backup, checkpoint independence");
}

/* Phase 14: the seventh archive bit through the real storage API.
   Tidelight records into the same seven-byte format 1 record under
   the same AppVar names, old handcrafted fixtures load with their
   exact masks, bit 7 stays rejected while bit 6 is now a real ending,
   and neither the checkpoint slots nor any Player byte ever share
   state with the archive. */
void tidelight_archive(void) {
    uint8_t mask = 0;
    unsigned before;
    Player loaded, before_p;

    /* Tidelight alone records into the same seven-byte format 1
       record; the checkpoint slot never moves. */
    memset(vars, 0, sizeof vars);
    vars[0].exists = true;
    vars[0].size = 18;
    memset(vars[0].data, 0x5a, 18);
    before_p = game.p;
    before = writes;
    assert(archive_record(TIDELIGHT, &mask));
    assert(writes == before + 1);
    assert(mask == BIT(TIDELIGHT) && mask == 0x40);
    assert(vars[2].exists && vars[2].size == 7);
    assert(vars[2].data[0] == 'S' && vars[2].data[1] == 'E' &&
           vars[2].data[2] == 1 && vars[2].data[4] == 0x40);
    assert(vars[0].exists && vars[0].size == 18 &&
           vars[0].data[0] == 0x5a && vars[0].data[17] == 0x5a);
    assert(!memcmp(&before_p, &game.p, sizeof before_p));

    /* Idempotent: already recorded in a verified copy, no write. */
    before = writes;
    assert(archive_record(TIDELIGHT, &mask) && writes == before);
    assert(mask == BIT(TIDELIGHT));

    /* Id ENDING_COUNT (7) and above never reach storage. */
    before = writes;
    mask = 0x5a;
    assert(!archive_record(ENDING_COUNT, &mask) && writes == before &&
           mask == 0x5a);

    /* Bit 7 alone is still rejected on read; bit 6 alone is the
       Tidelight bit and loads like any other valid ending mask. */
    memset(vars, 0, sizeof vars);
    put_record(2, 0, BIT(CHORUS));
    vars[2].data[4] = 0x80;
    fix_crc(2);
    assert(archive_load(&mask) == ARCHIVE_DAMAGED && mask == 0);
    memset(vars, 0, sizeof vars);
    put_record(2, 0, 0x40);
    assert(archive_load(&mask) == ARCHIVE_RECOVERED && mask == 0x40);

    /* Handcrafted old fixtures with valid checksums: 7.2's four-bit
       record, 10.2's five-bit record and Phase 11's six-bit record
       all load with their exact masks - one-way extension, no
       migration, and the old bit meanings never moved. */
    memset(vars, 0, sizeof vars);
    put_record(2, 9, 0x0f);
    put_record(3, 10, 0x0f);
    assert(archive_load(&mask) == ARCHIVE_READY && mask == 0x0f);
    memset(vars, 0, sizeof vars);
    put_record(2, 9, 0x1f);
    assert(archive_load(&mask) == ARCHIVE_RECOVERED && mask == 0x1f);
    memset(vars, 0, sizeof vars);
    put_record(2, 9, 0x3f);
    assert(archive_load(&mask) == ARCHIVE_RECOVERED && mask == 0x3f);

    /* Growing through every id keeps each earlier bit and ends at
       exactly the seven-bit mask. */
    memset(vars, 0, sizeof vars);
    mask = 0;
    for (uint8_t id = 0; id <= DAYBREAK; ++id) {
        assert(archive_record(id, &mask));
        assert(mask == (uint8_t)((1u << (id + 1)) - 1));
    }
    assert(archive_record(TIDELIGHT, &mask) && mask == 0x7f);
    assert(mask == ARCHIVE_VALID_MASK);

    /* A failed Tidelight write sets no bit and touches no storage;
       the retry (the ending screen's DEL) succeeds. */
    memset(vars, 0, sizeof vars);
    put_record(2, 0, BIT(DAYBREAK));
    mask = BIT(DAYBREAK);
    before = writes;
    fail_open = true;
    assert(!archive_record(TIDELIGHT, &mask) && writes == before &&
           !(mask & BIT(TIDELIGHT)));
    fail_open = false;
    assert(archive_record(TIDELIGHT, &mask) && (mask & BIT(TIDELIGHT)));
    assert(archive_load(&mask) == ARCHIVE_READY &&
           mask == (BIT(DAYBREAK) | BIT(TIDELIGHT)));

    /* Sequence wrap with Tidelight in play: serial 255 -> 0 picks the
       newer copy. */
    memset(vars, 0, sizeof vars);
    put_record(2, 255, BIT(TIDELIGHT));
    mask = BIT(TIDELIGHT);
    assert(archive_record(CHORUS, &mask));
    assert(vars[3].exists && vars[3].data[3] == 0);
    assert(archive_load(&mask) == ARCHIVE_READY &&
           mask == (BIT(TIDELIGHT) | BIT(CHORUS)));

    /* Ambiguous ordering fails closed with the union of both masks,
       Tidelight bit included, and refuses to write. */
    memset(vars, 0, sizeof vars);
    put_record(2, 4, BIT(TIDELIGHT));
    put_record(3, 4, BIT(CHORUS));
    before = writes;
    mask = 0;
    assert(archive_load(&mask) == ARCHIVE_IO_ERROR &&
           mask == (BIT(TIDELIGHT) | BIT(CHORUS)));
    mask = 0x5a;
    assert(!archive_record(WATCH, &mask) && writes == before && mask == 0x5a);

    /* Backup recovery keeps the Tidelight bit: one damaged copy
       leaves the other record as the truth. */
    memset(vars, 0, sizeof vars);
    put_record(2, 0, BIT(TIDELIGHT));
    put_record(3, 1, BIT(TIDELIGHT));
    assert(archive_load(&mask) == ARCHIVE_READY && mask == BIT(TIDELIGHT));
    vars[3].data[4] ^= 0x40;
    assert(archive_load(&mask) == ARCHIVE_RECOVERED && mask == BIT(TIDELIGHT));

    /* The archive and the checkpoint never share state: a save
       round-trip leaves the mask byte-for-byte alone, and no archive
       write ever changes a Player byte. */
    memset(vars, 0, sizeof vars);
    mask = BIT(TIDELIGHT);
    new_game();
    game.p.progress |= MEMORY_FLAGS;
    before_p = game.p;
    assert(save_write(&game.p));
    assert(mask == BIT(TIDELIGHT));
    assert(!memcmp(&before_p, &game.p, sizeof before_p));
    assert(save_load(&loaded) == READY);
    assert(mask == BIT(TIDELIGHT));

    memset(vars, 0, sizeof vars);
    game_init();
    puts("ok: seventh bit, bit6 valid/bit7 rejected, old fixtures, id bounds, failed write, wrap, backup, checkpoint independence");
}

/* ------------------------------------------------------------------ *
 * Phase 18: save reliability, checkpoint integrity and recovery.     *
 * ------------------------------------------------------------------ */

/* Handcraft an 18-byte checkpoint record with a correct CRC, for the
   serial matrix and for states the public writer cannot produce. */
static void put_save(uint8_t slot, uint8_t serial, const Player *p) {
    AppVar *a = &vars[slot];
    a->exists = true;
    a->size = 18;
    a->data[0] = 'S';
    a->data[1] = 'F';
    a->data[2] = 1;
    a->data[3] = serial;
    memcpy(a->data + 4, p, 12);
    fix_save_crc(slot);
}

/* The fake FileIOC must simulate what it claims: truncating opens,
   exact torn lengths, per-slot failures, released handles. A test may
   not pass because the mock silently failed to inject the fault. */
void harness_selftest(void) {
    Player p, copy;
    memset(vars, 0, sizeof vars);
    new_game();
    p = game.p;
    ops_clear();

    /* A first write truncates its slot, records exactly one write and
       touches only SFCEVA. */
    assert(save_write(&p));
    assert(vars[0].exists && vars[0].size == 18 && !vars[1].exists);
    assert((ops[0] & OP_OPEN_W) && !ops[1] && !ops[2] && !ops[3]);
    assert(!(touched & 0x0c)); /* the archive pair is never opened */
    assert(!active); /* the handle is released on the success path */

    /* The read path opens read-only on the same slot and closes. */
    ops_clear();
    assert(save_load(&copy) == READY && !memcmp(&copy, &p, sizeof copy));
    assert(ops[0] == (OP_OPEN_R | OP_READ | OP_CLOSE));
    assert(!ops[1] && !ops[2] && !ops[3] && !active);

    /* write_len cuts the record to exactly n bytes for every n in
       0..17; each cut is a reported failure, never a false success. */
    for (int n = 0; n < 18; ++n) {
        p.hp = (uint8_t)(1 + n % 20);
        write_len = n;
        unsigned before = writes;
        assert(!save_write(&p));
        assert(writes == before + 1); /* the truncating open still ran */
        assert(!active);              /* close still happened */
        write_len = -1;
        assert(save_write(&p)); /* the next write repairs the pair */
        assert(save_load(&copy) == READY && copy.hp == p.hp);
    }

    /* fail_size reports UINT16_MAX on exactly one handle: the other
       copy still reads (RECOVERED), but no write may proceed while
       one slot's ordering is uncertain. */
    p.hp = 7;
    assert(save_write(&p));
    fail_size = 1;
    assert(save_load(&copy) == RECOVERED);
    unsigned before = writes;
    assert(!save_write(&p) && writes == before && !active);
    fail_size = 0;

    /* fail_lookup fails an open even though the AppVar exists: that is
       I/O evidence, not a missing file and not damage. */
    fail_lookup = true;
    assert(save_load(&copy) == IO_ERROR);
    before = writes;
    assert(!save_write(&p) && writes == before && !active);
    fail_lookup = false;

    /* Per-slot masks only bite their own slot: with slot 0 the write
       target, a mask on slot 1 changes nothing. */
    p.hp = 6;
    put_save(0, 5, &p); /* both copies hold hp 6 */
    put_save(1, 6, &p);
    p.hp = 7;           /* a different payload forces a real write */
    fail_open_slots = 0x02;
    ops_clear();
    assert(save_write(&p)); /* slot 0 opens fine */
    assert((ops[0] & OP_OPEN_W) && !(ops[1] & OP_OPEN_W));
    assert(!(touched & 0x0c)); /* the archive pair is never opened */
    fail_open_slots = 0;
    assert(save_load(&copy) == READY && copy.hp == 7);

    /* A failing close still releases the handle. */
    /* A failing read close makes the pair uncertain: no write runs. */
    p.hp = 5;
    fail_close_slots = 0x02;
    before = writes;
    assert(!save_write(&p) && writes == before && !active);
    fail_close_slots = 0;
    /* A failing write close happens after the truncating open and the
       bytes: the call reports failure, the handle is released, and the
       record it wrote is exactly what the next load sees. */
    fail_wclose_slots = 0x02;
    before = writes;
    assert(!save_write(&p) && writes == before + 1);
    assert(!active);
    fail_wclose_slots = 0;
    assert(save_load(&copy) == READY && copy.hp == 5);

    memset(vars, 0, sizeof vars);
    ops_clear();
    writes = 0; /* the next group starts from a clean counter */
    game_init();
    puts("ok: harness truncation, torn lengths, per-slot faults, released handles");
}

/* The checkpoint pair's generation ordering as a dedicated matrix:
   equal sequences, every ambiguous distance, the wrap, and the exact
   replacement target after each selection. The established policy is
   preserved: equal sequences keep slot B deterministically (Phase 15),
   distances compare modulo 256 with B winning only when (B-A) < 128,
   and a write always targets the slot that is not the newest. */
void checkpoint_serial_matrix(void) {
    Player a, b, fresh, out;
    new_game();
    a = game.p;
    a.hp = 10;
    b = game.p;
    b.hp = 11;
    fresh = game.p;
    fresh.hp = 12;

    static const struct {
        uint8_t sa, sb;
        uint8_t winner; /* 0 = slot A, 1 = slot B */
    } cases[] = {
        {5, 5, 1},   /* equal sequences: B wins by rule */
        {5, 6, 1},   /* difference 1 */
        {5, 7, 1},   /* difference 2 */
        {5, 132, 1}, /* difference 127 */
        {5, 133, 0}, /* difference 128: unsafe distance, A kept */
        {5, 134, 0}, /* difference 129 */
        {5, 4, 0},   /* difference 255: B is older */
        {255, 0, 1}, /* 255 -> 0 wrap: B is newer */
        {200, 72, 0} /* difference 128 across the wrap */
    };
    for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        memset(vars, 0, sizeof vars);
        put_save(0, cases[i].sa, &a);
        put_save(1, cases[i].sb, &b);
        assert(save_load(&out) == READY);
        assert(out.hp == (cases[i].winner ? b.hp : a.hp));
        /* The next write lands on the loser's slot with the winner's
           serial plus one; the winner's bytes never move. */
        AppVar keep = vars[cases[i].winner];
        assert(save_write(&fresh));
        uint8_t target = cases[i].winner ? 0 : 1;
        assert(vars[target].data[3] ==
               (uint8_t)((cases[i].winner ? cases[i].sb : cases[i].sa) + 1));
        assert(!memcmp(&vars[cases[i].winner], &keep, sizeof keep));
        assert(save_load(&out) == READY && out.hp == fresh.hp);
    }

    /* Equal sequences with identical payloads: B still wins, and a
       changed payload writes to A with serial+1. */
    memset(vars, 0, sizeof vars);
    put_save(0, 9, &a);
    put_save(1, 9, &a);
    assert(save_load(&out) == READY && out.hp == a.hp);
    assert(save_write(&fresh));
    assert(vars[0].data[3] == 10 && vars[1].data[3] == 9);

    /* A damaged newest copy loses to the older one; the write repairs
       the damaged slot with a fresh serial. */
    memset(vars, 0, sizeof vars);
    put_save(0, 5, &a);
    put_save(1, 6, &b);
    vars[1].data[0] = 'X';
    assert(save_load(&out) == RECOVERED && out.hp == a.hp);
    assert(save_write(&fresh));
    assert(vars[1].data[3] == 6 && vars[1].data[4 + 3] == fresh.hp);
    assert(save_load(&out) == READY && out.hp == fresh.hp);

    /* A missing newest copy: the survivor reads, the missing slot is
       the write target. */
    memset(vars, 0, sizeof vars);
    put_save(0, 5, &a);
    assert(save_load(&out) == READY && out.hp == a.hp);
    assert(save_write(&fresh));
    assert(vars[1].exists && vars[1].data[3] == 6);

    /* An unreadable copy is never chosen as a write target: the pair
       stays untouched until the read succeeds again. */
    memset(vars, 0, sizeof vars);
    put_save(0, 5, &a); /* slot A newest */
    put_save(1, 4, &b);
    unsigned before = writes;
    fail_read_slots = 0x01;
    assert(save_load(&out) == RECOVERED && out.hp == b.hp);
    assert(!save_write(&fresh) && writes == before);
    fail_read_slots = 0;
    assert(save_load(&out) == READY && out.hp == a.hp);

    /* Repeated wraps with an occasional torn write: every recovery
       keeps loading the newest verified payload. */
    memset(vars, 0, sizeof vars);
    new_game();
    for (int i = 0; i < 300; ++i) {
        Player p = game.p;
        p.hp = (uint8_t)(1 + i % 20);
        if (i % 37 == 36) {
            write_len = 5;
            assert(!save_write(&p));
            write_len = -1;
        } else {
            assert(save_write(&p));
        }
        uint8_t state = save_load(&out);
        assert(state == READY || state == RECOVERED);
        if (state == READY) assert(out.hp == p.hp);
    }
    assert(save_write(&game.p)); /* final repair */
    assert(save_load(&out) == READY && out.hp == game.p.hp);
    assert(vars[0].size == 18 && vars[1].size == 18);

    memset(vars, 0, sizeof vars);
    writes = 0;
    game_init();
    puts("ok: checkpoint serial matrix, equal/128/wrap ordering, targets, stale backups");
}

/* Every possible torn checkpoint write, length 0 through 17, plus the
   open-then-crash case (length 0): no false success, the newer copy
   never moves, the partial record is never accepted, and the next
   write repairs the pair without touching the survivor. */
void checkpoint_torn_writes(void) {
    Player p, out;
    memset(vars, 0, sizeof vars);
    new_game();
    p = game.p;
    assert(save_write(&p)); /* slot A, serial 0 */
    p.hp = 15;
    assert(save_write(&p)); /* slot B, serial 1, newest */

    for (int n = 0; n < 18; ++n) {
        /* Whichever slot is older is the replacement target. */
        uint8_t target = (uint8_t)(vars[1].data[3] - vars[0].data[3]) < 128 ? 0 : 1;
        AppVar survivor = vars[1 - target];
        unsigned before = writes;
        ops_clear();
        p.hp = (uint8_t)(1 + n % 20); /* a legal payload the pair lacks */
        write_len = n;
        assert(!save_write(&p)); /* never reports success */
        write_len = -1;
        assert(!active); /* the handle was released */
        assert(writes == before + 1);
        assert((ops[target] & OP_OPEN_W) && !(ops[1 - target] & OP_OPEN_W));
        assert(!(touched & 0x0c)); /* no archive AppVar is opened */
        assert(!memcmp(&vars[1 - target], &survivor, sizeof survivor));
        assert(vars[target].exists && vars[target].size == (uint16_t)n);
        /* The surviving copy still answers, as RECOVERED (its partner
           is damaged, not absent), with its own bytes. */
        assert(save_load(&out) == RECOVERED && out.hp == survivor.data[4 + 3]);
        /* Recovery: the next write repairs the torn slot in place and
           never rewrites the survivor. */
        AppVar survivor_again = vars[1 - target];
        assert(save_write(&p)); /* RECOVERED forces the repair */
        assert(!memcmp(&vars[1 - target], &survivor_again, sizeof survivor_again));
        assert(vars[target].size == 18);
        assert(save_load(&out) == READY && out.hp == p.hp);
        /* Simulated restart: reinitialise, then load from storage. */
        game_init();
        assert(save_load(&game.p) == READY && game.p.hp == p.hp);
        p = game.p;
        p.hp = (uint8_t)(1 + n % 20);
    }
    /* Both copies are whole again. */
    assert(vars[0].size == 18 && vars[1].size == 18);
    assert(save_load(&out) == READY);

    memset(vars, 0, sizeof vars);
    writes = 0;
    game_init();
    puts("ok: every checkpoint torn-write length 0..17, survivor intact, repair, restart");
}

/* The ending archive's half of the same discipline: lengths 0 through
   6, no false unlock, the caller's mask untouched on failure, and the
   surviving record's mask never modified by the interrupted write. */
void archive_torn_writes(void) {
    uint8_t mask = 0x5a;
    memset(vars, 0, sizeof vars);
    assert(archive_record(CHORUS, &mask));
    assert(archive_record(ECHO, &mask)); /* both copies whole */

    for (int n = 0; n < 7; ++n) {
        /* A fresh pair each round: CHORUS and ECHO recorded, SILENCE
           never recorded, so the attempt cannot be an idempotent
           no-op hiding a torn write. */
        memset(&vars[2], 0, sizeof vars[2]);
        memset(&vars[3], 0, sizeof vars[3]);
        mask = 0;
        assert(archive_record(CHORUS, &mask));
        assert(archive_record(ECHO, &mask));
        /* The older copy is the replacement target. */
        uint8_t target = (uint8_t)(vars[3].data[3] - vars[2].data[3]) < 128 ? 2 : 3;
        AppVar survivor = vars[5 - target]; /* 2+3 = 5 */
        unsigned before = writes;
        ops_clear();
        mask = 0x5a;
        write_len = n;
        assert(!archive_record(SILENCE, &mask)); /* no false success */
        write_len = -1;
        assert(!active);
        assert(writes == before + 1);
        assert((ops[target] & OP_OPEN_W) && !(ops[5 - target] & OP_OPEN_W));
        assert(!(touched & 0x03)); /* no checkpoint AppVar is opened */
        assert(!memcmp(&vars[5 - target], &survivor, sizeof survivor));
        assert(vars[target].size == (uint16_t)n);
        assert(mask == 0x5a); /* the caller's mask never moves on failure */
        /* The intact copy still reads with its own mask. */
        uint8_t expect = survivor.data[4];
        assert(archive_load(&mask) == ARCHIVE_RECOVERED && mask == expect);
        /* Recovery records the ending by repairing the torn copy. */
        assert(archive_record(SILENCE, &mask));
        assert(mask == (uint8_t)(expect | BIT(SILENCE)));
        assert(vars[target].size == 7);
        assert(archive_load(&mask) == ARCHIVE_READY &&
               mask == (uint8_t)(expect | BIT(SILENCE)));
        /* Simulated restart. */
        game_init();
        assert(archive_load(&game.archive_mask) == ARCHIVE_READY);
        assert(game.archive_mask == (uint8_t)(expect | BIT(SILENCE)));
        /* Idempotent repeat: already recorded, no extra write. */
        unsigned still = writes;
        mask = 0;
        assert(archive_record(SILENCE, &mask) && writes == still);
    }

    memset(vars, 0, sizeof vars);
    writes = 0;
    game_init();
    puts("ok: every archive torn-write length 0..6, no false unlock, mask untouched, repair");
}

/* Per-slot open/read/size/close failures across all four AppVars:
   the read status tells the truth, the write side fails closed, the
   surviving copy never moves, handles are always released, and the
   other persistence pair is never opened. */
void slot_failure_matrix(void) {
    Player p, out;
    uint8_t mask;
    memset(vars, 0, sizeof vars);
    new_game();
    p = game.p;
    p.hp = 18;
    assert(save_write(&p));
    p.hp = 19;
    assert(save_write(&p)); /* both checkpoint copies whole */
    mask = 0;
    assert(archive_record(CHORUS, &mask));
    assert(archive_record(ECHO, &mask)); /* both archive copies whole */

    for (uint8_t slot = 0; slot < 4; ++slot) {
        uint8_t other_pair = slot < 2 ? 0x0c : 0x03;

        /* A failed read-open on an existing copy is I/O evidence: the
           other copy still answers (RECOVERED) and no write proceeds. */
        unsigned before = writes;
        ops_clear();
        fail_ro_slots = (uint8_t)(1u << slot);
        if (slot < 2) {
            /* The surviving copy is the other slot: hp 18 in slot 0,
               hp 19 in slot 1. */
            assert(save_load(&out) == RECOVERED &&
                   out.hp == (slot == 0 ? 19 : 18));
            assert(!save_write(&p));
        } else {
            /* The surviving copy is the other slot: slot 2 holds
               CHORUS, slot 3 holds CHORUS|ECHO. */
            uint8_t live = slot == 2 ? (BIT(CHORUS) | BIT(ECHO)) : BIT(CHORUS);
            assert(archive_load(&mask) == ARCHIVE_RECOVERED && mask == live);
            mask = 0x5a;
            assert(!archive_record(SILENCE, &mask) && mask == 0x5a);
        }
        assert(writes == before && !active);
        assert(!(touched & other_pair)); /* the other pair stays closed */
        fail_ro_slots = 0;

        /* A failed read on one slot: same truthful statuses, same
           fail-closed write, survivor byte-identical. */
        AppVar keep[2];
        memcpy(keep, &vars[slot & ~1u], sizeof keep);
        before = writes;
        ops_clear();
        fail_read_slots = (uint8_t)(1u << slot);
        if (slot < 2) {
            assert(save_load(&out) == RECOVERED &&
                   out.hp == (slot == 0 ? 19 : 18));
            assert(!save_write(&p));
        } else {
            uint8_t live = slot == 2 ? (BIT(CHORUS) | BIT(ECHO)) : BIT(CHORUS);
            assert(archive_load(&mask) == ARCHIVE_RECOVERED && mask == live);
            mask = 0x5a;
            assert(!archive_record(WATCH, &mask) && mask == 0x5a);
        }
        assert(writes == before && !active);
        assert(!memcmp(&vars[slot & ~1u], keep, sizeof keep));
        assert(!(touched & other_pair));
        fail_read_slots = 0;

        /* A failed size query is the same uncertain read. */
        before = writes;
        fail_size = (uint8_t)(slot + 1);
        if (slot < 2) {
            assert(save_load(&out) == RECOVERED);
            assert(!save_write(&p));
        } else {
            assert(archive_load(&mask) == ARCHIVE_RECOVERED);
            mask = 0x5a;
            assert(!archive_record(WATCH, &mask) && mask == 0x5a);
        }
        assert(writes == before && !active);
        fail_size = 0;

        /* A failed close on the read path: uncertain, fail closed. */
        before = writes;
        fail_close_slots = (uint8_t)(1u << slot);
        if (slot < 2) {
            assert(save_load(&out) == RECOVERED);
            assert(!save_write(&p));
        } else {
            assert(archive_load(&mask) == ARCHIVE_RECOVERED);
            mask = 0x5a;
            assert(!archive_record(WATCH, &mask) && mask == 0x5a);
        }
        assert(writes == before && !active);
        fail_close_slots = 0;
        assert(!(touched & other_pair));
    }

    /* Write-open precision: the mask bites only the slot it names,
       and only when that slot is the replacement target. */
    memset(vars, 0, sizeof vars);
    p.hp = 18;
    assert(save_write(&p)); /* slot 0, serial 0 */
    p.hp = 19;
    assert(save_write(&p)); /* slot 1, serial 1; next target is 0 */
    p.hp = 17;
    fail_open_slots = 0x02; /* non-target: the write still lands */
    ops_clear();
    assert(save_write(&p));
    assert((ops[0] & OP_OPEN_W) && !(ops[1] & OP_OPEN_W));
    fail_open_slots = 0;
    /* Newest is now slot 0, so the target is slot 1. */
    p.hp = 16;
    unsigned before = writes;
    fail_open_slots = 0x02;
    assert(!save_write(&p) && writes == before && !active);
    fail_open_slots = 0;
    assert(save_load(&out) == READY && out.hp == 17);

    /* Same precision for the archive writer. */
    memset(vars, 0, sizeof vars);
    mask = 0;
    assert(archive_record(CHORUS, &mask)); /* slot 2, serial 0 */
    assert(archive_record(ECHO, &mask));   /* slot 3, serial 1; target 2 */
    before = writes;
    fail_open_slots = 0x04;
    mask = 0x5a;
    assert(!archive_record(SILENCE, &mask) && writes == before && mask == 0x5a);
    fail_open_slots = 0;
    fail_open_slots = 0x08; /* non-target: never bites */
    assert(archive_record(SILENCE, &mask));
    fail_open_slots = 0;
    assert(archive_load(&mask) == ARCHIVE_READY &&
           mask == (BIT(CHORUS) | BIT(ECHO) | BIT(SILENCE)));

    /* Re-establish a checkpoint pair (the archive precision block
       cleared the table) and prove both-unreadable is IO_ERROR: never
       DAMAGED, and the output Player never moves from unverified
       bytes. */
    memset(&vars[0], 0, sizeof vars[0]);
    memset(&vars[1], 0, sizeof vars[1]);
    p.hp = 17;
    assert(save_write(&p));
    assert(save_load(&out) == READY && out.hp == 17);
    Player sentinel = out;
    fail_read = true;
    assert(save_load(&out) == IO_ERROR && !memcmp(&out, &sentinel, sizeof out));
    fail_read = false;
    /* Both archive copies unreadable: ARCHIVE_IO_ERROR, mask 0. */
    fail_read = true;
    mask = 0x5a;
    assert(archive_load(&mask) == ARCHIVE_IO_ERROR && mask == 0);
    mask = 0x5a;
    assert(!archive_record(SILENCE, &mask) && mask == 0x5a);
    fail_read = false;

    /* Everything is readable again and still healthy. */
    assert(save_load(&out) == READY && out.hp == 17);
    assert(archive_load(&mask) == ARCHIVE_READY &&
           mask == (BIT(CHORUS) | BIT(ECHO) | BIT(SILENCE)));

    memset(vars, 0, sizeof vars);
    writes = 0;
    game_init();
    puts("ok: per-slot open/read/size/close matrix, fail closed, pair isolation");
}

/* The archive's generation ordering as a dedicated matrix. The
   established ambiguity policy is preserved: equal sequences with
   different masks and distances of exactly 128 report ARCHIVE_IO_ERROR
   with the union of both masks and refuse to write; every other pair
   orders modulo 256 and the writer targets the slot that is not the
   newest. */
void archive_serial_matrix(void) {
    uint8_t mask;
    unsigned before;

    /* Equal sequences, identical masks: not ambiguous; B wins. */
    memset(vars, 0, sizeof vars);
    put_record(2, 4, BIT(CHORUS));
    put_record(3, 4, BIT(CHORUS));
    assert(archive_load(&mask) == ARCHIVE_READY && mask == BIT(CHORUS));
    assert(archive_record(ECHO, &mask));
    assert(vars[2].data[3] == 5); /* target was the non-newest slot */
    assert(archive_load(&mask) == ARCHIVE_READY &&
           mask == (BIT(CHORUS) | BIT(ECHO)));

    /* Normal distances order correctly and pick the right target. */
    static const struct {
        uint8_t sa, sb;
        uint8_t winner;
    } cases[] = {
        {5, 6, 1},   /* difference 1: B */
        {5, 132, 1}, /* difference 127: B */
        {5, 134, 0}, /* difference 129: A */
        {5, 4, 0},   /* difference 255: A (B older) */
        {255, 0, 1}  /* wrap: B newer */
    };
    for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        memset(vars, 0, sizeof vars);
        put_record(2, cases[i].sa, BIT(CHORUS));
        put_record(3, cases[i].sb, BIT(ECHO));
        uint8_t winner_mask = cases[i].winner ? BIT(ECHO) : BIT(CHORUS);
        assert(archive_load(&mask) == ARCHIVE_READY && mask == winner_mask);
        assert(archive_record(SILENCE, &mask));
        uint8_t target = cases[i].winner ? 2 : 3;
        uint8_t loser = 5 - target;
        assert((vars[target].data[4] & BIT(SILENCE)) &&
               !(vars[loser].data[4] & BIT(SILENCE)));
        assert(vars[target].data[3] ==
               (uint8_t)((cases[i].winner ? cases[i].sb : cases[i].sa) + 1));
    }

    /* Ambiguity keeps refusing writes and exposing the union. */
    memset(vars, 0, sizeof vars);
    put_record(2, 7, BIT(CHORUS));
    put_record(3, 7, BIT(WATCH));
    before = writes;
    mask = 0x5a;
    assert(archive_load(&mask) == ARCHIVE_IO_ERROR &&
           mask == (BIT(CHORUS) | BIT(WATCH)));
    uint8_t seen = mask; /* the union the loader exposed */
    assert(!archive_record(SILENCE, &mask) && writes == before && mask == seen);
    memset(vars, 0, sizeof vars);
    put_record(2, 0, BIT(CHORUS));
    put_record(3, 128, BIT(WATCH));
    before = writes;
    mask = 0x5a;
    assert(archive_load(&mask) == ARCHIVE_IO_ERROR &&
           mask == (BIT(CHORUS) | BIT(WATCH)));
    seen = mask;
    assert(!archive_record(SILENCE, &mask) && writes == before && mask == seen);

    /* One valid and one unreadable: readable, never writable. */
    memset(vars, 0, sizeof vars);
    put_record(2, 3, BIT(CHORUS));
    put_record(3, 4, BIT(CHORUS) | BIT(ECHO));
    before = writes;
    fail_read_slots = 0x04; /* SFCETA, handle 3 */
    assert(archive_load(&mask) == ARCHIVE_RECOVERED &&
           mask == (BIT(CHORUS) | BIT(ECHO)));
    mask = 0x5a;
    assert(!archive_record(SILENCE, &mask) && writes == before && mask == 0x5a);
    fail_read_slots = 0;
    assert(archive_load(&mask) == ARCHIVE_READY &&
           mask == (BIT(CHORUS) | BIT(ECHO)));

    /* One valid and one missing: reads, then repairs the absent slot. */
    memset(vars, 0, sizeof vars);
    put_record(2, 9, BIT(DAYBREAK));
    assert(archive_load(&mask) == ARCHIVE_RECOVERED && mask == BIT(DAYBREAK));
    assert(archive_record(TIDELIGHT, &mask));
    assert(vars[3].exists && vars[3].data[3] == 10);
    assert(archive_load(&mask) == ARCHIVE_READY &&
           mask == (BIT(DAYBREAK) | BIT(TIDELIGHT)));

    /* Two unreadable: IO_ERROR with mask 0, no write. */
    memset(vars, 0, sizeof vars);
    put_record(2, 0, BIT(CHORUS));
    put_record(3, 1, BIT(ECHO));
    fail_read = true;
    before = writes;
    mask = 0x5a;
    assert(archive_load(&mask) == ARCHIVE_IO_ERROR && mask == 0);
    mask = 0x5a; /* sentinel: a failed record must not move it */
    assert(!archive_record(SILENCE, &mask) && writes == before && mask == 0x5a);
    fail_read = false;

    memset(vars, 0, sizeof vars);
    writes = 0;
    game_init();
    puts("ok: archive serial matrix, ambiguity unions, targets, unreadable pairs");
}

/* Every Player byte swept through all 256 values against explicit,
   hand-pinned expectations. The base state is a legal fresh game, so
   each rejection comes from one named rule — never from a damaged
   checksum (records are written through the real writer, which only
   emits valid CRCs), never from a blanket "reject everything". */
void player_validation_sweep(void) {
    Player base, p;
    memset(vars, 0, sizeof vars);
    new_game();
    base = game.p; /* BEACH (40,80), hp 20, stock 2/1, nothing set */

    /* HP: every value in 1..max_hp(base) is legal, 0 and above the
       cap are not. */
    for (int v = 0; v < 256; ++v) {
        p = base;
        p.hp = (uint8_t)v;
        assert(save_write(&p) == (v >= 1 && v <= 20));
    }

    /* Room with fixed standable coordinates: only the two rooms the
       early-game rule allows (Clack not yet resolved), and only where
       the coordinates actually stand. */
    for (int v = 0; v < 256; ++v) {
        p = base;
        p.room = (uint8_t)v;
        bool expect = v <= LOCKS && can_stand((uint8_t)v, 40, 80);
        assert(save_write(&p) == expect);
    }

    /* X and Y on the fresh room: exactly the standable positions. */
    for (int v = 0; v < 256; ++v) {
        p = base;
        p.x = (uint8_t)v;
        assert(save_write(&p) == can_stand(BEACH, v, 80));
    }
    for (int v = 0; v < 256; ++v) {
        p = base;
        p.y = (uint8_t)v;
        assert(save_write(&p) == can_stand(BEACH, 40, v));
    }

    /* cleared at the fresh base: only 0, Clack, or Clack+Nib. Every
       other bit pattern trips one named story rule (Briar's chimes,
       the branch, Gale, Vesper, Morrow) or a reserved bit. */
    static const uint8_t legal_cleared[] = {0, BIT(CLACK),
                                            (uint8_t)(BIT(CLACK) | BIT(NIB))};
    for (int v = 0; v < 256; ++v) {
        p = base;
        p.cleared = (uint8_t)v;
        bool expect = false;
        for (unsigned i = 0; i < sizeof legal_cleared; ++i)
            expect = expect || v == legal_cleared[i];
        assert(save_write(&p) == expect);
    }

    /* spared with every keeper cleared (and the chimes sung): every
       subset of the six keeper bits is legal; bits outside the mask
       are not, and spared can never exceed cleared. */
    p = base;
    p.cleared = ALL_KEEPERS;
    p.tune = 3;
    for (int v = 0; v < 256; ++v) {
        p.spared = (uint8_t)v;
        assert(save_write(&p) == ((v & ~ALL_KEEPERS) == 0));
    }

    /* progress with a fully resolved player: all eight bits are
       individually legal; bit 7 additionally requires all three
       Echoes (Vesper is already set here). */
    p = base;
    p.cleared = ALL_KEEPERS;
    p.tune = 3;
    for (int v = 0; v < 256; ++v) {
        p.progress = (uint8_t)v;
        bool expect = !(v & SHOAL_RESONANCE) ||
                      (v & MEMORY_FLAGS) == MEMORY_FLAGS;
        assert(save_write(&p) == expect);
    }

    /* letter: without Clack only UNSENT/CARRIED survive the early
       gate; with Clack every defined state does. */
    for (int v = 0; v < 256; ++v) {
        p = base;
        p.letter = (uint8_t)v;
        assert(save_write(&p) == (v <= CARRIED));
    }
    p = base;
    p.cleared = BIT(CLACK);
    for (int v = 0; v < 256; ++v) {
        p.letter = (uint8_t)v;
        assert(save_write(&p) == (v <= DELIVERED));
    }

    /* tune: 0 only without Clack, 0..3 with Clack, exactly 3 once
       Briar is cleared. */
    for (int v = 0; v < 256; ++v) {
        p = base;
        p.tune = (uint8_t)v;
        assert(save_write(&p) == (v == 0));
    }
    p = base;
    p.cleared = BIT(CLACK);
    for (int v = 0; v < 256; ++v) {
        p.tune = (uint8_t)v;
        assert(save_write(&p) == (v <= 3));
    }
    p.cleared = (uint8_t)(BIT(CLACK) | BIT(BRIAR));
    for (int v = 0; v < 256; ++v) {
        p.tune = (uint8_t)v;
        assert(save_write(&p) == (v == 3));
    }

    /* charm: at the fresh base only NONE — SHELL is earned with the
       delivered letter and LENS with the Grotto cache, and neither
       earn-condition can coexist with the early gate here. */
    for (int v = 0; v < 256; ++v) {
        p = base;
        p.charm = (uint8_t)v;
        assert(save_write(&p) == (v == NONE));
    }
    /* Fully earned: every defined charm passes, nothing above 3.
       Branch keepers cleared (Briar forces the chime) because the
       memory flags include the STAIR cache. */
    p = base;
    p.cleared = (uint8_t)(BIT(CLACK) | BRANCHES);
    p.tune = 3;
    p.letter = DELIVERED;
    p.progress = (uint8_t)(BIT(GROTTO) | MEMORY_FLAGS);
    for (int v = 0; v < 256; ++v) {
        p.charm = (uint8_t)v;
        assert(save_write(&p) == (v <= TIDEGLASS));
    }

    /* Items: bun cap rises with the Beach cache, tea cap with the
       two cache bits that grant it. */
    for (int v = 0; v < 256; ++v) {
        p = base;
        p.stock[BUN] = (uint8_t)v;
        assert(save_write(&p) == (v <= 2));
        p.progress = BIT(BEACH);
        assert(save_write(&p) == (v <= 4));
        p = base;
        /* The STAIR cache sits behind the branch keepers (Briar and
           Nib), and clearing Briar requires the chime at three. */
        p.cleared = (uint8_t)(BIT(CLACK) | BRANCHES);
        p.tune = 3;
        p.stock[TEA] = (uint8_t)v;
        assert(save_write(&p) == (v <= 1));
        p.progress = BIT(LOCKS) | BIT(STAIR);
        assert(save_write(&p) == (v <= 3));
    }

    /* Individually legal bytes that are impossible together. */
    p = base;
    p.cleared = 0;
    p.progress = BIT(GROTTO); /* cache before Clack */
    assert(!save_write(&p));
    p = base;
    p.cleared = (uint8_t)(BIT(CLACK) | BIT(GALE)); /* Gale before Briar+Nib */
    assert(!save_write(&p));
    p = base;
    /* Morrow spared while Vesper is unresolved (Briar's chime sung so
       that rule is not what rejects it). */
    p.cleared = (uint8_t)(BIT(CLACK) | BRANCHES | BIT(GALE) | BIT(MORROW));
    p.tune = 3;
    p.spared = BIT(MORROW);
    assert(!save_write(&p));
    p = base;
    p.cleared = ALL_KEEPERS;
    p.tune = 3;
    p.progress = SHOAL_RESONANCE; /* resonance without the Echoes */
    assert(!save_write(&p));
    p.room = SEALED;
    assert(!save_write(&p));

    /* A handcrafted mid-game record with a correct CRC loads: the
       validator really does accept legal bytes, it does not reject
       everything that reaches it. */
    p = base;
    p.cleared = (uint8_t)(BIT(CLACK) | BIT(BRIAR) | BIT(NIB));
    p.tune = 3;
    p.letter = DELIVERED;
    p.room = WOOD;
    p.x = 40;
    p.y = 88;
    p.hp = 26;
    p.progress = BIT(BEACH) | BIT(LOCKS) | BIT(QUAY) | MEMORY_KEEL;
    put_save(0, 3, &p);
    memset(&vars[1], 0, sizeof vars[1]);
    Player loaded;
    assert(save_load(&loaded) == READY && !memcmp(&loaded, &p, sizeof p));

    memset(vars, 0, sizeof vars);
    writes = 0;
    game_init();
    puts("ok: all 256 values per field, pinned story rules, valid-CRC accepts");
}

/* A process dying between any two storage operations, followed by a
   cold boot, must always come back on the documented status and make
   progress on the next write. Every step is separated by game_init()
   so nothing relies on process state surviving the crash. */
void restart_recovery(void) {
    Player p, out;

    /* The good crash: save_write returned, then everything died. */
    memset(vars, 0, sizeof vars);
    new_game();
    p = game.p;
    p.hp = 14;
    assert(save_write(&p));
    game_init();
    assert(save_load(&out) == READY && out.hp == 14);

    /* The older copy is unreadable at boot: the newest record still
       answers (RECOVERED), no write proceeds while the I/O is broken,
       and the first good save restores a clean pair. */
    memset(vars, 0, sizeof vars);
    new_game();
    p = game.p;
    p.hp = 16;
    assert(save_write(&p)); /* slot 0, serial 0 */
    p.hp = 15;
    assert(save_write(&p)); /* slot 1, serial 1; slot 0 is the older copy */
    fail_read_slots = 0x01;
    game_init();
    assert(save_load(&out) == RECOVERED && out.hp == 15);
    unsigned before = writes;
    assert(!save_write(&p) && writes == before); /* fail closed */
    fail_read_slots = 0;
    assert(save_write(&p)); /* first good save rewrites the older slot */
    game_init();
    assert(save_load(&out) == READY && out.hp == 15);

    /* Death inside the first open (truncate, no payload): the target
       is left empty and the survivor holds the older record. */
    memset(vars, 0, sizeof vars);
    new_game();
    p = game.p;
    p.hp = 13;
    assert(save_write(&p));
    p.hp = 12;
    write_len = 0;
    assert(!save_write(&p));
    write_len = -1;
    game_init();
    assert(save_load(&out) == RECOVERED && out.hp == 13);
    p.hp = 12;
    assert(save_write(&p));
    game_init();
    assert(save_load(&out) == READY && out.hp == 12);

    /* Torn first copy, then death: same recovery, byte for byte. */
    memset(vars, 0, sizeof vars);
    new_game();
    p = game.p;
    p.hp = 11;
    assert(save_write(&p));
    p.hp = 10;
    write_len = 9;
    assert(!save_write(&p));
    write_len = -1;
    game_init();
    assert(save_load(&out) == RECOVERED && out.hp == 11);
    p.hp = 10;
    assert(save_write(&p)); /* repair carries the new payload */
    game_init();
    assert(save_load(&out) == READY && out.hp == 10);

    /* The archive through the same deaths. */
    memset(vars, 0, sizeof vars);
    uint8_t mask = 0;
    assert(archive_record(CHORUS, &mask));
    game_init();
    /* One whole copy is enough to read, but the archive reports
       RECOVERED until both copies exist. */
    assert(archive_load(&mask) == ARCHIVE_RECOVERED && mask == BIT(CHORUS));
    write_len = 0;
    mask = 0;
    assert(!archive_record(ECHO, &mask)); /* target truncated, then death */
    write_len = -1;
    game_init();
    mask = 0;
    assert(archive_load(&mask) == ARCHIVE_RECOVERED && mask == BIT(CHORUS));
    assert(archive_record(ECHO, &mask));
    game_init();
    assert(archive_load(&mask) == ARCHIVE_READY &&
           mask == (BIT(CHORUS) | BIT(ECHO)));

    /* Both copies of both files gone: a truly empty machine reports
       MISSING and takes the first save of the new game. */
    memset(vars, 0, sizeof vars);
    new_game();
    assert(save_load(&out) == MISSING);
    mask = 0;
    assert(archive_load(&mask) == ARCHIVE_MISSING && mask == 0);
    p = game.p;
    assert(save_write(&p));
    assert(archive_record(DAYBREAK, &mask));
    game_init();
    assert(save_load(&out) == READY);
    /* One archive copy: readable, reported as recovered. */
    assert(archive_load(&mask) == ARCHIVE_RECOVERED && mask == BIT(DAYBREAK));

    memset(vars, 0, sizeof vars);
    writes = 0;
    game_init();
    puts("ok: crash between any two operations, cold boot, next save repairs");
}

/* The documented contracts: NULL never crashes, an uncertain read is
   its own status (never DAMAGED), output Players only move after
   verification, a failed archive write never touches the caller's
   mask, and the output-pointer of every entry point is honoured. */
void api_contract(void) {
    Player p, out, sentinel;

    /* NULL players: refused, no crash, no storage touched. */
    memset(vars, 0, sizeof vars);
    unsigned before = writes;
    assert(!save_write(NULL));
    assert(save_load(NULL) == MISSING);
    assert(writes == before);
    new_game();

    /* An unreadable pair is IO_ERROR, and the caller's Player is
       left exactly as it was — no decode from unverified bytes. */
    p = game.p;
    p.hp = 15;
    assert(save_write(&p));
    sentinel = p;
    out = sentinel;
    fail_read = true;
    assert(save_load(&out) == IO_ERROR);
    assert(!memcmp(&out, &sentinel, sizeof out));
    fail_read = false;

    /* An empty machine: MISSING with the output untouched too. */
    memset(vars, 0, sizeof vars);
    out = sentinel;
    assert(save_load(&out) == MISSING);
    assert(!memcmp(&out, &sentinel, sizeof out));

    /* IO evidence refuses a write before anything is truncated. */
    memset(vars, 0, sizeof vars);
    new_game();
    p = game.p;
    p.hp = 17;
    assert(save_write(&p));
    before = writes;
    fail_close = true; /* the read-close in latest() fails */
    assert(!save_write(&p) && writes == before && !active);
    fail_close = false;

    /* A NULL ending pointer still records; a failed record never
       writes through a non-NULL one. */
    memset(vars, 0, sizeof vars);
    uint8_t m = 0;
    assert(archive_record(CHORUS, NULL)); /* NULL is allowed */
    assert(archive_record(ECHO, &m));
    assert(m == (BIT(CHORUS) | BIT(ECHO)));
    fail_read = true;
    m = 0x5a;
    assert(!archive_record(SILENCE, &m) && m == 0x5a);
    fail_read = false;
    assert(archive_load(&m) == ARCHIVE_READY &&
           m == (BIT(CHORUS) | BIT(ECHO)));

    /* A refused archive write leaves the whole table alone. */
    memset(vars, 0, sizeof vars);
    m = 0;
    assert(archive_record(CHORUS, &m));
    assert(archive_record(ECHO, &m));
    uint8_t keep = vars[2].data[4];
    before = writes;
    fail_open_slots = 0x04;
    assert(!archive_record(SILENCE, &m) && writes == before);
    fail_open_slots = 0;
    assert(vars[2].data[4] == keep);

    memset(vars, 0, sizeof vars);
    writes = 0;
    game_init();
    puts("ok: NULL guards, IO_ERROR output contract, mask untouched on refusal");
}

/* The checkpoint and the archive fail independently: a broken
   checkpoint never blocks an archive write and vice versa, and the
   two files never share storage. */
void checkpoint_archive_independence(void) {
    Player p, out;
    uint8_t mask;

    memset(vars, 0, sizeof vars);
    new_game();
    p = game.p;
    p.hp = 14;
    assert(save_write(&p));
    mask = 0;
    assert(archive_record(CHORUS, &mask));
    assert(archive_record(ECHO, &mask)); /* both files healthy */

    /* The checkpoint pair is unreadable: the archive still reads and
       records. */
    AppVar ckpt[2];
    memcpy(ckpt, vars, sizeof ckpt);
    fail_read_slots = 0x03;
    assert(save_load(&out) == IO_ERROR);
    assert(archive_load(&mask) == ARCHIVE_READY);
    mask = 0;
    assert(archive_record(SILENCE, &mask));
    assert(mask == (BIT(CHORUS) | BIT(ECHO) | BIT(SILENCE)));
    /* The archive writes did not touch the checkpoint table. */
    assert(!memcmp(ckpt, vars, sizeof ckpt));
    fail_read_slots = 0;
    assert(save_load(&out) == READY && out.hp == 14);

    /* The archive pair is unreadable: the checkpoint still loads and
       saves. */
    fail_read_slots = 0x0c;
    assert(archive_load(&mask) == ARCHIVE_IO_ERROR && mask == 0);
    p.hp = 13;
    assert(save_write(&p));
    /* and the archive records are still there, byte for byte. */
    fail_read_slots = 0;
    assert(archive_load(&mask) == ARCHIVE_READY &&
           mask == (BIT(CHORUS) | BIT(ECHO) | BIT(SILENCE)));
    assert(save_load(&out) == READY && out.hp == 13);

    /* The archive's failed write path never moves a checkpoint byte
       and the checkpoint's failed write path never moves an archive
       byte. */
    mask = BIT(CHORUS);
    uint8_t a0 = vars[2].data[0], a1 = vars[2].data[1];
    uint8_t c0 = vars[0].data[0], c1 = vars[0].data[1];
    p.hp = 12; /* payload differs, so an open really happens */
    fail_open_slots = 0x03;
    unsigned before = writes;
    assert(!save_write(&p) && writes == before);
    fail_open_slots = 0;
    fail_open_slots = 0x0c;
    before = writes;
    mask = 0;
    assert(!archive_record(WATCH, &mask) && writes == before);
    fail_open_slots = 0;
    assert(vars[2].data[0] == a0 && vars[2].data[1] == a1);
    assert(vars[0].data[0] == c0 && vars[0].data[1] == c1);
    assert(save_load(&out) == READY && out.hp == 13);

    memset(vars, 0, sizeof vars);
    writes = 0;
    game_init();
    puts("ok: checkpoint and archive fail independently, no shared storage");
}

/* The title's storage status: Continue only lights for a verified
   Player (READY or RECOVERED), "No save yet" appears only on a
   genuinely empty machine, and an I/O failure is neither of those —
   it must never claim "No save yet" and never light Continue. */
void storage_status_ui(void) {
    Player p;

    Input confirm = {0};
    input_update(&confirm.play, SECOND);

    /* Empty machine: MISSING lights New, and pressing Continue says
       "No save yet" — the only state that may. */
    memset(vars, 0, sizeof vars);
    new_game();
    title_screen();
    assert(game.save_state == MISSING);
    assert(!game.row);
    game.row = 1;
    assert(game_step(&confirm));
    assert(game.scene == TITLE);
    assert(game.notice && !strcmp(game.notice, "No save yet"));

    /* A healthy save: READY lights Continue, no notice. */
    p = game.p;
    p.hp = 18;
    assert(save_write(&p));
    title_screen();
    assert(game.save_state == READY);
    assert(game.row == 1);
    assert(!game.notice);

    /* A torn-then-recovered machine still loads and lights Continue. */
    p.hp = 17;
    write_len = 9;
    assert(!save_write(&p));
    write_len = -1;
    title_screen();
    assert(game.save_state == RECOVERED);
    assert(game.row == 1);
    assert(!game.notice);

    /* An I/O failure: no Continue, and pressing it never claims
       "No save yet" — no notice at all, the passive hint carries the
       state instead. */
    fail_read = true;
    title_screen();
    assert(game.save_state == IO_ERROR);
    assert(!game.row);
    game.row = 1;
    assert(game_step(&confirm));
    assert(game.scene == TITLE);
    assert(!game.notice);
    fail_read = false;

    /* Both copies damaged: neither usable nor empty — again no
       Continue and no false "No save yet". Break both checksums
       without repairing them. */
    fail_read = false;
    vars[0].data[0] = 'X';
    vars[1].data[0] = 'X';
    title_screen();
    assert(game.save_state == DAMAGED);
    assert(!game.row);
    game.row = 1;
    assert(game_step(&confirm));
    assert(game.scene == TITLE);
    assert(!game.notice); /* never "No save yet", never a load */
    /* Continue would never decode those bytes. */
    Player sentinel = game.p;
    assert(!save_usable(DAMAGED));
    assert(save_load(&game.p) == DAMAGED);
    assert(!memcmp(&game.p, &sentinel, sizeof sentinel));

    memset(vars, 0, sizeof vars);
    writes = 0;
    game_init();
    puts("ok: title status truth, no false No-save-yet, Continue only when verified");
}
