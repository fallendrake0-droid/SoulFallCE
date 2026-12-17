#ifndef WORLD_H
#define WORLD_H

#include <stdbool.h>
#include <stdint.h>

/* The original seven room ids keep their 1.0 meanings; Glass Shoal
   (Phase 12) is appended before ROOM_COUNT as the eighth room. */
enum RoomId { BEACH, LOCKS, QUAY, WOOD, GROTTO, STAIR, CROWN, SHOAL, ROOM_COUNT, SEALED = 255 };
enum Direction { WEST, EAST, NORTH, SOUTH };
/* The five story keepers keep their 1.0 ids; Morrow (Phase 12) is the
   optional sixth entry appended before KEEPERS. KEEPERS itself stays
   the "no keeper" sentinel used by keeper-less rooms. */
enum Keeper { CLACK, BRIAR, NIB, GALE, VESPER, MORROW, KEEPERS };
/* Phase 13: the three Glass Song stations sit between BELL and the
   doorways, so `tile >= EXIT_W` keeps meaning exactly "doorway" and no
   station can ever be read as an exit id. Doorway ids shift together;
   nothing persists them. */
enum Tile {
    EMPTY, ROCK, TREES, CRYSTALS, WATER, HOUSE, COLUMN,
    BOARD, PIP, FEN, SPRING, CACHE, RAIN, BUDDING, FLOWER,
    MEMORY, KEEPER, BELL,
    POOL_KEEL, POOL_LANTERN, SHORE_DAWN,
    EXIT_W, EXIT_E, EXIT_N, EXIT_S
};
/* Numeric values are checkpoint data: 0-2 keep their 1.0 meaning and
   Tideglass (Phase 10) is a one-way extension at 3. */
enum Charm { NONE = 0, SHELL = 1, LENS = 2, TIDEGLASS = 3, CHARM_COUNT = 4 };
enum Letter { UNSENT, CARRIED, DELIVERED };
enum Item { BUN, TEA, ITEMS };

#define BIT(n) (1u << (n))
/* Two explicit keeper masks (Phase 12). STORY_KEEPERS is the original
   five story keepers (bits 0..4, value 0x1f) and gates every ending
   rule exactly as before; ALL_KEEPERS is all six entries (0..5, value
   0x3f) for validation and the six-lights HUD. Morrow is optional, so
   no ending may ever test against ALL_KEEPERS. */
#define STORY_KEEPERS (BIT(VESPER + 1) - 1)
#define ALL_KEEPERS (BIT(KEEPERS) - 1)
#define BRANCHES (BIT(BRIAR) | BIT(NIB))
#define CACHE_ROOMS (BIT(BEACH) | BIT(LOCKS) | BIT(GROTTO) | BIT(STAIR))
/* The three memory fragments (Phase 8) share the old caches byte at
   offset 8. Cache bits keep their 1.0 positions; the three free bits
   become the echoes, and bit 7 (Phase 13) records the Glass Song. */
#define MEMORY_KEEL BIT(2)
#define MEMORY_LANTERN BIT(3)
#define MEMORY_DAWN BIT(6)
#define MEMORY_FLAGS (MEMORY_KEEL | MEMORY_LANTERN | MEMORY_DAWN)
/* Phase 13: the previously reserved bit 7 of the progress byte records
   the completed Glass Song resonance. It is the same byte at offset 8 —
   not a new field, not a new AppVar. PROGRESS_FLAGS therefore covers
   all eight bits (0xff); every existing bit keeps its 1.0/Phase 8
   position and meaning. */
#define SHOAL_RESONANCE BIT(7)
/* Every progress bit the save validator may accept. */
#define PROGRESS_FLAGS (CACHE_ROOMS | MEMORY_FLAGS | SHOAL_RESONANCE)

typedef struct {
    uint8_t room, x, y, hp, stock[ITEMS];
    uint8_t cleared, spared, progress, letter, tune, charm;
} Player;

/* One 3-byte rectangle per feature, in 16 px tiles. Positions are relative
   to the 256 x 160 walkable field. Width and height are never zero. */
typedef struct { uint8_t kind, pos, size; } Stamp;
/* The low nibble becomes the high nibble of a pixel offset. */
#define TILE_X(s) ((uint8_t)((s)->pos << 4))
#define TILE_Y(s) ((s)->pos & 240)
#define TILE_W(s) ((uint8_t)((s)->size << 4))
#define TILE_H(s) ((s)->size & 240)

typedef struct {
    const char *name;
    const Stamp *map;
    uint8_t exit[4];
    uint8_t keeper;
} Room;

extern const Room rooms[ROOM_COUNT];
extern const char *const item_names[ITEMS];
extern const char *const charms[CHARM_COUNT];
extern const char *const keeper_names[KEEPERS];
/* The single portrait mapping: the five original contiguous keeper
   sprites (CRAB..DRAGON) plus Morrow's appended sprite. Invalid ids
   fail safely to the neutral stone and never index an array. */
uint8_t keeper_sprite(uint8_t keeper);
uint8_t count_bits(uint8_t bits);
uint8_t max_hp(const Player *p);
void heal(uint8_t amount);
bool use_item(uint8_t id);
void switch_charm(void);
/* Pure unlock test shared by the pause menu, the save validator and the
   charm cycle: no globals, no rendering, no mutation of the Player. */
bool charm_unlocked(const Player *player, uint8_t charm);
/* Phase 11: the five preconditions of the secret sixth ending, checked
   together. Pure predicate over the Player — it never writes, and a
   NULL player simply means no. */
bool daybreak_ready(const Player *player);
/* Phase 13: the full Glass Song prerequisites — standing in the Shoal,
   all three Echoes carried, Tideglass worn, resonance not yet sung.
   Pure and NULL-safe: it reads only the Player and never writes. */
bool resonance_ready(const Player *player);
/* Phase 14: the seventh ending. Every precondition of Daybreak, plus
   Morrow kept alive and the resonance found; the optional parts stay
   optional. Pure and NULL-safe: it reads only the Player and never
   writes. */
bool tidelight_ready(const Player *player);
bool can_stand(uint8_t room, int x, int y);
bool locked(uint8_t dir);

/* World map (Phase 5). Pure helpers over the authoritative rooms[] data:
   no drawing, no globals, no save state. The node table is one byte pair
   per room; atlas_link visits each reciprocal connection exactly once. */
enum AtlasKeeper { ATLAS_NONE, ATLAS_OPEN, ATLAS_BEATEN, ATLAS_SPARED };
/* Node centres inside the pause-panel interior (x39..280, y48..197). */
bool atlas_node(uint8_t room, uint8_t *x, uint8_t *y);
/* True when (room, dir) is the side that draws the connection. */
bool atlas_link(const Player *p, uint8_t room, uint8_t dir,
                uint8_t *peer, bool *locked_passage);
uint8_t atlas_keeper(const Player *p, uint8_t room);
bool world_exit_locked(uint8_t room, uint8_t dir, const Player *p);

/* Field journal (Phase 7): pure views over the authoritative Player
   bytes. They never modify the player, never allocate and never keep a
   progress copy of their own. Unknown inputs fail safely. */
enum JournalKeeperState {
    JOURNAL_UNKNOWN, JOURNAL_UNRESOLVED, JOURNAL_DEFEATED, JOURNAL_SPARED
};
/* Spared implies cleared, so the spared test comes first. */
uint8_t journal_keeper_state(const Player *player, uint8_t keeper);
/* Popcount of the player's cache bits restricted to CACHE_ROOMS. */
uint8_t journal_cache_count(const Player *player);
/* Phase 8: the three memory fragments. room_memory_bit maps a room to
   its fragment flag (0 when the room has none); journal_memory_count
   counts only MEMORY_FLAGS, so caches and echoes never mix. Both are
   pure and fail safe on NULL or invalid input. */
uint8_t room_memory_bit(uint8_t room);
uint8_t journal_memory_count(const Player *player);
void world_step(uint8_t keys, uint8_t press);
uint8_t nearby(void);
const char *target_name(uint8_t tile);
const char *objective(void);
void new_game(void);

#endif
