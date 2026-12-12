#include <assert.h>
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
    a->data[4] = mask & 0x0f;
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
    corrupt(10, BIT(GALE)); corrupt(11, 1); corrupt(12, BIT(QUAY));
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
       never reaches storage. */
    before = writes;
    assert(archive_record(CHORUS, &mask) && mask == (BIT(CHORUS) | BIT(ECHO)));
    assert(!archive_record(4, &mask) && writes == before);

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
    vars[2].data[4] = 0x10;
    fix_crc(2);
    assert(archive_load(&mask) == ARCHIVE_DAMAGED);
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
