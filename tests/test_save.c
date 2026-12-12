#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <fileioc.h>
#include "game.h"
#include "save.h"

typedef struct {
    uint8_t data[64];
    uint16_t size;
    bool exists;
} AppVar;

static AppVar vars[2];
static uint8_t active, fail_size;
static bool fail_open, fail_lookup, short_write, fail_read, fail_close, low_ram;
static unsigned writes;

uint8_t ti_Open(const char *name, const char *mode) {
    assert(!active);
    assert(!strcmp(name, "SFCEVA") || !strcmp(name, "SFCEVB"));
    int i = name[5] - 'A';
    if (*mode == 'w') {
        if (fail_open) return 0;
        vars[i].exists = true;
        vars[i].size = 0;
        ++writes;
    } else {
        assert(!strcmp(mode, "r"));
        if (fail_lookup || !vars[i].exists) return 0;
    }
    return active = i + 1;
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
    return vars[name[5] - 'A'].exists;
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
