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
    if (*mode == 'w') {
        if (fail_open) return 0;
        vars[i].exists = true;
        vars[i].size = 0;
        ++writes;
    } else {
        assert(!strcmp(mode, "r"));
        if (fail_lookup || !vars[i].exists) return 0;
    }
    return active = (uint8_t)(i + 1);
}

int ti_Close(uint8_t handle) {
    assert(handle && handle == active);
    active = 0;
    return !fail_close;
}

uint16_t ti_GetSize(uint8_t handle) {
    assert(handle && handle == active);
    if (handle == fail_size) return UINT16_MAX;
    return vars[handle - 1].size;
}

size_t ti_Read(void *dest, size_t size, size_t count, uint8_t handle) {
    if (fail_read) return 0;
    assert(size * count <= ti_GetSize(handle));
    memcpy(dest, vars[handle - 1].data, size * count);
    return count;
}

size_t ti_Write(const void *src, size_t size, size_t count, uint8_t handle) {
    assert(handle && handle == active);
    AppVar *a = &vars[handle - 1];
    assert(size * count <= sizeof a->data);
    a->size = (size * count) >> short_write;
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
    fail_read = true;
    assert(save_load(&copy) == DAMAGED);
    fail_read = false;
    fail_close = true;
    assert(save_load(&copy) == DAMAGED);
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
