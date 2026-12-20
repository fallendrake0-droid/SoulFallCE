#include <stddef.h>
#include "game.h"
#include "world.h"
#include "art.h"

#define PATCH(k,x,y,w,h) { k, ((y) << 4) | (x), ((h) << 4) | (w) }
#define AT(k,x,y) PATCH(k,x,y,1,1)
#define END {0,0,0}

/* Phase 13 progress-bit contract: the four cache bits and the three
   echo bits keep their exact 1.0/Phase 8 values, the Glass Song owns
   exactly bit 7, the three features never overlap and the validator's
   mask covers all eight bits. */
_Static_assert(CACHE_ROOMS == 0x33, "Cache bits must keep their 1.0 positions");
_Static_assert(MEMORY_FLAGS == 0x4c, "Echo bits must keep their Phase 8 positions");
_Static_assert(SHOAL_RESONANCE == 0x80, "Resonance must be progress bit 7");
_Static_assert(PROGRESS_FLAGS == 0xff, "All eight progress bits are valid");
_Static_assert(!(CACHE_ROOMS & MEMORY_FLAGS) && !(CACHE_ROOMS & SHOAL_RESONANCE) &&
               !(MEMORY_FLAGS & SHOAL_RESONANCE), "Progress features must not overlap");

static const Stamp beach[] = {
    PATCH(WATER,0,0,2,3), PATCH(WATER,0,7,3,3), AT(ROCK,3,8),
    PATCH(ROCK,4,0,3,1), PATCH(TREES,12,0,3,2), AT(TREES,14,2),
    PATCH(ROCK,9,7,2,3), AT(ROCK,11,9), PATCH(TREES,15,8,1,2),
    AT(BOARD,5,3), AT(PIP,8,5), AT(CACHE,13,7),
    AT(MEMORY,5,6), END /* the memory of the Keel */
};
static const Stamp locks[] = {
    PATCH(ROCK,0,0,2,2), PATCH(WATER,3,0,2,6), AT(COLUMN,2,5),
    PATCH(ROCK,0,9,4,1), PATCH(WATER,7,4,2,6), AT(COLUMN,8,3),
    PATCH(WATER,11,0,2,3), PATCH(CRYSTALS,11,8,3,2), AT(COLUMN,15,3),
    AT(COLUMN,15,6), AT(BOARD,5,7), AT(CACHE,6,1), AT(KEEPER,13,5), END
};
static const Stamp quay[] = {
    PATCH(HOUSE,1,1,2,2), PATCH(HOUSE,13,1,2,2), PATCH(HOUSE,2,7,2,2),
    PATCH(HOUSE,12,7,2,2), PATCH(WATER,4,0,2,2), PATCH(WATER,10,0,2,2),
    AT(COLUMN,6,0), AT(COLUMN,9,0), AT(TREES,0,8), AT(TREES,15,8),
    AT(BOARD,6,7), AT(FEN,5,3), AT(SPRING,10,5),
    AT(MEMORY,8,2), END /* the memory of the Lantern */
};
static const Stamp wood[] = {
    PATCH(TREES,0,0,4,2), PATCH(TREES,13,0,3,2), PATCH(TREES,4,3,2,4),
    PATCH(TREES,0,6,3,4), PATCH(TREES,10,2,1,3), PATCH(TREES,13,5,3,2),
    PATCH(WATER,8,4,2,2), PATCH(TREES,14,8,2,2), AT(BOARD,6,1),
    AT(RAIN,12,2), AT(BUDDING,2,4), AT(FLOWER,12,8), AT(KEEPER,7,7), END
};
static const Stamp grotto[] = {
    PATCH(CRYSTALS,0,0,4,2), PATCH(WATER,2,7,4,3), PATCH(WATER,6,2,2,4),
    PATCH(CRYSTALS,9,0,1,3), PATCH(CRYSTALS,9,5,1,4),
    PATCH(WATER,11,3,5,1), PATCH(CRYSTALS,14,0,2,2), PATCH(CRYSTALS,13,8,3,2),
    AT(BOARD,4,5), AT(CACHE,11,1), AT(KEEPER,12,6),
    AT(MEMORY,4,2), END /* the memory of the Dawn */
};
static const Stamp stair[] = {
    PATCH(ROCK,0,0,4,3), PATCH(ROCK,12,0,4,3), PATCH(WATER,0,3,2,7),
    PATCH(WATER,14,3,2,7), PATCH(WATER,2,6,4,1), PATCH(WATER,10,6,4,1),
    AT(COLUMN,6,1), AT(COLUMN,9,1), AT(COLUMN,6,8), AT(COLUMN,9,8),
    AT(BOARD,4,4), AT(CACHE,12,4), AT(KEEPER,8,3), END
};
static const Stamp crown[] = {
    /* The east water splits around a dry landing (y64..95) so the
       Phase 12 Glass Shoal doorway at (248, 69..91) is walkable; the
       bell, keeper and every other Crown feature keep their places. */
    PATCH(WATER,0,0,3,10), PATCH(WATER,13,0,3,4), PATCH(WATER,13,6,3,4),
    PATCH(CRYSTALS,3,0,2,2), PATCH(CRYSTALS,11,0,2,2),
    AT(COLUMN,5,3), AT(COLUMN,10,3), AT(COLUMN,5,7), AT(COLUMN,10,7),
    AT(BELL,7,1), AT(KEEPER,8,5), END
};
/* Glass Shoal (Phase 12): a pale shore beyond Crown's east landing.
   The west doorway band (tiles 0,4 and 0,5) stays clear for the entry
   spawn at (8,80); the centre is open floor around the keeper and the
   sign, with three shallow glass pools and crystal outcrops. */
static const Stamp shoal[] = {
    PATCH(CRYSTALS,0,0,3,2), PATCH(CRYSTALS,12,0,3,2),
    PATCH(ROCK,5,0,2,1), PATCH(WATER,0,6,3,4),
    PATCH(WATER,6,7,4,3), PATCH(WATER,13,6,3,4),
    AT(ROCK,2,4), AT(ROCK,12,6), AT(CRYSTALS,8,1),
    AT(BOARD,5,2), AT(KEEPER,10,4),
    /* Phase 13: the three Glass Song stations, each on its own free
       tile - reached from a neighbour, never treated as an exit. */
    AT(POOL_KEEL,3,3), AT(POOL_LANTERN,7,5), AT(SHORE_DAWN,13,3), END
};

const Room rooms[ROOM_COUNT] = {
    /*                               West     East    North   South */
    {"Wreck Beach", beach,       {SEALED, LOCKS,   SEALED, SEALED}, KEEPERS},
    {"Salt Locks",  locks,       {BEACH,  QUAY,    SEALED, SEALED}, CLACK},
    {"Lamplow",     quay,        {LOCKS,  GROTTO,  STAIR,  WOOD},   KEEPERS},
    {"Bellwood",    wood,        {SEALED, SEALED,  QUAY,   SEALED}, BRIAR},
    {"Ink Grotto",  grotto,      {QUAY,   SEALED,  SEALED, SEALED}, NIB},
    {"Wind Stair",  stair,       {SEALED, SEALED,  CROWN,  QUAY},   GALE},
    {"Bell Crown",  crown,       {SEALED, SHOAL,   SEALED, STAIR},  VESPER},
    {"Glass Shoal", shoal,       {CROWN,  SEALED,  SEALED, SEALED}, MORROW}
};

const char *const keeper_names[] = {"Clack", "Briar", "Nib", "Gale", "Vesper", "Morrow"};

/* One bounded portrait per keeper: the five original contiguous ids
   plus Morrow's appended sprite. Invalid ids read as the neutral
   stone, so no caller can ever index out of range. */
static const uint8_t keeper_portraits[KEEPERS] = {
    CRAB, DEER, SQUID, HERON, DRAGON, GLASSBIRD
};
_Static_assert(sizeof keeper_portraits == KEEPERS, "One portrait per keeper");

uint8_t keeper_sprite(uint8_t keeper) {
    return keeper < KEEPERS ? keeper_portraits[keeper] : STONE;
}
const char *const item_names[] = {"Brine bun  +9", "Glow tea  +18"};
/* Row width is 177 px inside the pause box; Tideglass abbreviates the
   effect words so the label stays inside its box at font scale 1. */
const char *const charms[] = {"No charm", "Shell  -1 damage", "Lens  +2 attack",
                              "Tideglass  +1 atk, -1 dmg"};

uint8_t count_bits(uint8_t bits) {
    uint8_t n = 0;
    while (bits) {
        bits &= bits - 1;
        ++n;
    }
    return n;
}

/* The keeper ladder, plus the permanent Glass Song bonus: exactly two
   more once resonance is sung (progress bit 7). One formula, used by
   the HUD, healing, validation and the reward itself. */
uint8_t max_hp(const Player *p) {
    return (uint8_t)(20 + 2 * count_bits(p->cleared) +
                     ((p->progress & SHOAL_RESONANCE) ? 2 : 0));
}

void heal(uint8_t amount) {
    uint8_t hp = max_hp(&game.p);
    unsigned sum = game.p.hp + amount;
    game.p.hp = sum > hp ? hp : (uint8_t)sum;
}

bool use_item(uint8_t id) {
    if (id >= ITEMS || !game.p.stock[id] || game.p.hp == max_hp(&game.p)) return false;
    --game.p.stock[id];
    heal(id == BUN ? 9 : 18);
    return true;
}

bool charm_unlocked(const Player *player, uint8_t charm) {
    if (!player || charm >= CHARM_COUNT) return false;
    if (charm == NONE) return true;
    if (charm == SHELL) return player->letter == DELIVERED;
    if (charm == LENS) return (player->progress & BIT(GROTTO)) != 0;
    return (player->progress & MEMORY_FLAGS) == MEMORY_FLAGS;
}

/* The secret sixth ending (Phase 11, unchanged in Phase 12). All five
   story conditions, and nothing else: every one of the original five
   story keepers spared (STORY_KEEPERS — the optional Morrow bit is
   masked away), every memory and every cache recorded, the letter
   delivered, the chime at three. Difficulty, charms, HP, inventory and
   the shoal are deliberately absent, so DAYBREAK is reachable from any
   playthrough that did the work, with Morrow unresolved, defeated or
   spared. NULL means no player, so no. */
bool daybreak_ready(const Player *player) {
    return player != NULL &&
           (player->spared & STORY_KEEPERS) == STORY_KEEPERS &&
           (player->progress & MEMORY_FLAGS) == MEMORY_FLAGS &&
           (player->progress & CACHE_ROOMS) == CACHE_ROOMS &&
           player->letter == DELIVERED &&
           player->tune == 3;
}

/* Phase 13: every Glass Song prerequisite in one pure predicate. The
   puzzle lives only in the Shoal, needs all three Echoes carried and
   Tideglass worn, and is over once resonance is recorded; Morrow's
   state, difficulty, HP, caches, letter, chimes and endings are never
   read. NULL means no player, so no. */
bool resonance_ready(const Player *player) {
    return player != NULL && player->room == SHOAL &&
           (player->progress & MEMORY_FLAGS) == MEMORY_FLAGS &&
           player->charm == TIDEGLASS &&
           !(player->progress & SHOAL_RESONANCE);
}

/* Phase 14: the seventh ending holds when the five Keepers are all
   kept, all three Echoes are remembered, every cache was opened, the
   letter arrived, all three chimes were tuned, Morrow was spared and
   the Glass Song was already found: Daybreak's five conditions plus
   exactly the two additions that make the shoal complete. The optional
   parts (Morrow, resonance) are tested exactly as specified - neither
   may block any other ending - and the resonance bit proves the
   puzzle, so nothing here re-runs it. NULL, a broken chain and an
   untouched shoal all say no. The check has no Tideglass, HP,
   inventory, difficulty or ordering test and never writes. */
bool tidelight_ready(const Player *player) {
    return player != NULL &&
           (player->spared & STORY_KEEPERS) == STORY_KEEPERS &&
           (player->progress & MEMORY_FLAGS) == MEMORY_FLAGS &&
           (player->progress & CACHE_ROOMS) == CACHE_ROOMS &&
           player->letter == DELIVERED &&
           player->tune == 3 &&
           (player->spared & BIT(MORROW)) != 0 &&
           (player->progress & SHOAL_RESONANCE) != 0;
}

/* NONE -> SHELL -> LENS -> TIDEGLASS -> NONE, skipping anything the
   player has not unlocked. At most CHARM_COUNT - 1 probes, so one call
   performs one selection and always terminates, even from a corrupt
   current value, which recovers to NONE. */
void switch_charm(void) {
    uint8_t cur = game.p.charm < CHARM_COUNT ? game.p.charm : NONE;
    for (uint8_t step = 1; step < CHARM_COUNT; ++step) {
        uint8_t next = (uint8_t)(cur + step);
        if (next >= CHARM_COUNT) next = (uint8_t)(next - CHARM_COUNT);
        if (charm_unlocked(&game.p, next)) {
            game.p.charm = next;
            return;
        }
    }
    game.p.charm = NONE;
}

bool can_stand(uint8_t room, int x, int y) {
    if (room >= ROOM_COUNT || x < 8 || x > 248 || y < 8 || y > 152) return false;
    /* A 10x10 footprint. Subtracting in unsigned arithmetic tests the
       lower and upper edges together, including near the left/top walls.
       Memory fragments are glow, not scenery: they never block a step,
       so old checkpoints that stand on their tiles still validate. */
    for (const Stamp *s = rooms[room].map; s->kind; ++s) {
        if (s->kind == MEMORY) continue;
        if ((unsigned)(x + 4 - TILE_X(s)) < (unsigned)(TILE_W(s) + 9) &&
            (unsigned)(y + 4 - TILE_Y(s)) < (unsigned)(TILE_H(s) + 9)) return false;
    }
    return true;
}

/* The story gates, answerable for any room so the world map can show a
   passage the player is not standing in. The gameplay entry point below
   keeps its old signature and behaviour. */
bool world_exit_locked(uint8_t room, uint8_t dir, const Player *p) {
    uint8_t done = p->cleared;
    return (dir == EAST && room == LOCKS && !(done & BIT(CLACK))) ||
           (dir == NORTH && ((room == QUAY && (done & BRANCHES) != BRANCHES) ||
                             (room == STAIR && !(done & BIT(GALE))))) ||
           /* Phase 12: Crown's east landing opens only once Vesper is
              resolved (defeated or spared — either sets the bit). */
           (dir == EAST && room == CROWN && !(done & BIT(VESPER)));
}

bool locked(uint8_t dir) {
    return world_exit_locked(game.p.room, dir, &game.p);
}

/* Map node centres, one pair per room, in RoomId order. Every centre sits
   inside the pause panel with room for its label below and its keeper
   light above; _Static_assert keeps the table tied to ROOM_COUNT. */
static const uint8_t atlas_nodes[ROOM_COUNT][2] = {
    /* BEACH */ {66, 122},  /* LOCKS */ {114, 122},
    /* QUAY  */ {162, 122}, /* WOOD  */ {162, 158},
    /* GROTTO*/ {210, 122}, /* STAIR */ {162, 96},
    /* CROWN */ {162, 70},  /* SHOAL */ {210, 70}
};
_Static_assert(sizeof atlas_nodes == ROOM_COUNT * 2, "One node per room");

bool atlas_node(uint8_t room, uint8_t *x, uint8_t *y) {
    if (room >= ROOM_COUNT || !x || !y) return false;
    *x = atlas_nodes[room][0];
    *y = atlas_nodes[room][1];
    return true;
}

/* Draw each connection once: the lower room id owns reciprocal pairs, and
   a one-way exit is drawn from its own side. The lock state comes from
   both ends, so a gate blocks the line no matter which side it is on. */
bool atlas_link(const Player *p, uint8_t room, uint8_t dir,
                uint8_t *peer, bool *locked_passage) {
    if (room >= ROOM_COUNT || dir > SOUTH || !p || !peer || !locked_passage)
        return false;
    uint8_t other = rooms[room].exit[dir];
    if (other == SEALED || other >= ROOM_COUNT) return false;
    uint8_t back = dir ^ 1; /* WEST<->EAST, NORTH<->SOUTH */
    if (other < room && rooms[other].exit[back] == room) return false;
    *peer = other;
    *locked_passage = world_exit_locked(room, dir, p) ||
                      world_exit_locked(other, back, p);
    return true;
}

/* Keeper light state for a room: none, unresolved, defeated, spared.
   Spared wins over defeated so a peaceful clear reads as spared. */
uint8_t atlas_keeper(const Player *p, uint8_t room) {
    if (!p || room >= ROOM_COUNT || rooms[room].keeper >= KEEPERS) return ATLAS_NONE;
    uint8_t bit = (uint8_t)BIT(rooms[room].keeper);
    if (p->spared & bit) return ATLAS_SPARED;
    if (p->cleared & bit) return ATLAS_BEATEN;
    return ATLAS_OPEN;
}

/* Returns false when the doorway is sealed or locked, so callers can use
   the result instead of guessing from the redraw flag. */
static bool cross(uint8_t dir) {
    Player *p = &game.p;
    uint8_t next = rooms[p->room].exit[dir];
    if (next == SEALED || locked(dir)) return false;
    /* The paired, two-tile openings line up exactly. Keep the other axis.
       Facing is never changed here: the caller has already faced travel. */
    p->room = next;
    if (dir <= EAST) p->x = dir == WEST ? 248 : 8;
    else p->y = dir == NORTH ? 152 : 8;
    /* Phase 13: the Glass Song sequence is transient and room-local —
       crossing any doorway (leaving or entering the Shoal) starts it
       over. Completed resonance lives in Player.progress and is never
       touched here. */
    game.shoal_step = 0;
    screen(FIELD);
    return true;
}

/* The nearest stamp the player may interact with, or NULL. Ties keep the
   first entry in map order, exactly as nearby() always has. */
static const Stamp *nearest(void) {
    const Player *p = &game.p;
    const Room *r = &rooms[p->room];
    int best = 32;
    const Stamp *found = NULL;
    for (const Stamp *s = r->map; s->kind; ++s) {
        if (s->kind < BOARD) continue;
        int dx = p->x - TILE_X(s) - 8, dy = p->y - TILE_Y(s) - 8;
        if (dx < 0) dx = -dx;
        if (dy < 0) dy = -dy;
        if (dx <= 23 && dy <= 23 && dx + dy < best) {
            found = s;
            best = dx + dy;
        }
    }
    return found;
}

uint8_t nearby(void) {
    const Player *p = &game.p;
    const Room *r = &rooms[p->room];
    const Stamp *s = nearest();
    if (s) return s->kind;
    if (p->y >= 69 && p->y <= 91) {
        if (p->x <= 15 && r->exit[WEST] != SEALED) return EXIT_W;
        if (p->x >= 241 && r->exit[EAST] != SEALED) return EXIT_E;
    }
    if (p->x >= 117 && p->x <= 139) {
        if (p->y <= 15 && r->exit[NORTH] != SEALED) return EXIT_N;
        if (p->y >= 145 && r->exit[SOUTH] != SEALED) return EXIT_S;
    }
    return EMPTY;
}

const char *target_name(uint8_t tile) {
    static const char *const names[] = {
        "Read", "Pip", "Fen", "Rest", "Chest", "Rain", "Bud", "Flower",
        [MEMORY - BOARD] = "Memory"
    };
    /* Phase 15: validate every input before indexing. The footer only
       ever passes nearby() tiles, but a sealed direction, an unknown
       room or a keeper-less room must still fail safely instead of
       reading rooms[SEALED] or keeper_names[KEEPERS]. */
    if (game.p.room >= ROOM_COUNT) return "Inspect";
    if (tile >= EXIT_W) {
        uint8_t dir = (uint8_t)(tile - EXIT_W);
        uint8_t to = dir <= SOUTH ? rooms[game.p.room].exit[dir] : SEALED;
        if (to >= ROOM_COUNT) return "Sealed door";
        return locked(dir) ? "Locked gate" : rooms[to].name;
    }
    if (tile == KEEPER) {
        uint8_t k = rooms[game.p.room].keeper;
        return k < KEEPERS ? keeper_names[k] : "Inspect";
    }
    if (tile == BELL) return "Tide Bell";
    /* Phase 13: the three stations are named explicitly before the
       sparse names[] table, which only covers BOARD..MEMORY. */
    if (tile == POOL_KEEL) return "Keel Pool";
    if (tile == POOL_LANTERN) return "Lantern Pool";
    if (tile == SHORE_DAWN) return "Dawn Shore";
    return tile >= BOARD && tile <= MEMORY ? names[tile - BOARD] : "Inspect";
}

uint8_t journal_keeper_state(const Player *p, uint8_t keeper) {
    if (!p || keeper >= KEEPERS) return JOURNAL_UNKNOWN;
    uint8_t bit = (uint8_t)BIT(keeper);
    if (p->spared & bit) return JOURNAL_SPARED;
    if (p->cleared & bit) return JOURNAL_DEFEATED;
    return JOURNAL_UNRESOLVED;
}

uint8_t journal_cache_count(const Player *p) {
    if (!p) return 0;
    return count_bits((uint8_t)(p->progress & CACHE_ROOMS));
}

/* The fragment each room holds, or 0 for a room with none. Pure: it
   reads only the room id, so an invalid room fails safely. */
uint8_t room_memory_bit(uint8_t room) {
    switch (room) {
    case BEACH:  return MEMORY_KEEL;
    case QUAY:   return MEMORY_LANTERN;
    case GROTTO: return MEMORY_DAWN;
    default:     return 0;
    }
}

/* Echoes found, 0..3. Only MEMORY_FLAGS count, so cache bits (and any
   reserved bit) can never inflate the total. */
uint8_t journal_memory_count(const Player *p) {
    if (!p) return 0;
    return count_bits((uint8_t)(p->progress & MEMORY_FLAGS));
}

const char *objective(void) {
    switch (game.p.room) {
    case BEACH: return "East to the locks";
    case LOCKS: return locked(EAST) ? "Meet Clack" : "East to Lamplow";
    case QUAY:
        /* Phase 17: a carried letter has exactly one valid next action
           and Fen is standing here; it never overrides a fresh state
           and it is never implied for an ending it does not gate. */
        if (game.p.letter == CARRIED) return "Deliver the letter";
        if (!(game.p.cleared & BIT(BRIAR))) return "South: Bellwood";
        if (!(game.p.cleared & BIT(NIB))) return "East: Ink Grotto";
        return "North: Wind Stair";
    case WOOD:
        if (!game.p.tune) return "Read the sign";
        if (game.p.tune < 3) return game.p.tune == 1 ? "Ring Bud" : "Ring Flower";
        return game.p.cleared & BIT(BRIAR) ? "North to town" : "Wake Briar";
    case GROTTO: return game.p.cleared & BIT(NIB) ? "West to town" : "Find Nib";
    case STAIR: return locked(NORTH) ? "Meet Gale" : "Climb north";
    /* The optional shoal objective never replaces a main-story one. */
    case SHOAL: return game.p.cleared & BIT(MORROW) ? "West to Bell Crown"
                                                    : "Meet Morrow";
    default: return game.p.cleared & BIT(VESPER) ? "Touch the Bell" : "Face Vesper";
    }
}

/* Face the given enum Direction. Facing is presentation only: it is never
   saved and never moves the player. */
static void face(uint8_t dir) {
    game.facing = dir;
}

/* Turn toward the centre of an interaction target. The horizontal axis
   wins ties so a target straight up or down still reads as such. */
static void face_stamp(const Stamp *s) {
    if (!s) return;
    int dx = TILE_X(s) + 8 - game.p.x, dy = TILE_Y(s) + 8 - game.p.y;
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    if (!ax && !ay) return;
    if (ax >= ay && ax) face(dx < 0 ? WEST : EAST);
    else face(dy < 0 ? NORTH : SOUTH);
}

/* Alternates which axis moves during a diagonal step. Reset whenever the
   player is not pressing both axes, so a straight line always starts on
   the horizontal axis. */
static uint8_t stride;

void world_step(uint8_t keys, uint8_t press) {
    Player *p = &game.p;
    if (press & OK) {
        uint8_t tile = nearby();
        if (tile >= EXIT_W) {
            /* Face the doorway; a locked gate still opens its prompt. */
            face((uint8_t)(tile - EXIT_W));
            if (locked(tile - EXIT_W)) interact(tile);
            else cross((uint8_t)(tile - EXIT_W));
        } else {
            /* Face whatever the player is about to read or talk to. */
            face_stamp(nearest());
            interact(tile);
        }
        return;
    }
    if (!(keys & (LEFT | RIGHT | UP | DOWN))) {
        game.walk = 0;
        stride = 0;
        return;
    }
    int x = p->x + (keys & RIGHT ? 2 : 0) - (keys & LEFT ? 2 : 0);
    int y = p->y + (keys & DOWN ? 2 : 0) - (keys & UP ? 2 : 0);
    int dx = x - p->x, dy = y - p->y;
    if (dx || dy) {
        /* Face the movement: a direction newly pressed this step wins.
           Otherwise a steady hold keeps its facing axis while that axis
           still moves - so holding a diagonal does not flicker - and a
           pure single-axis move re-faces when the facing axis stops
           contributing. Opposing keys cancel their own component. */
        int tx = (press & RIGHT ? 2 : 0) - (press & LEFT ? 2 : 0);
        int ty = (press & DOWN ? 2 : 0) - (press & UP ? 2 : 0);
        bool horiz = game.facing == WEST || game.facing == EAST;
        if (tx && dx) face((uint8_t)(dx < 0 ? WEST : EAST));
        else if (ty && dy) face((uint8_t)(dy < 0 ? NORTH : SOUTH));
        else if (dx && !dy && !horiz) face((uint8_t)(dx < 0 ? WEST : EAST));
        else if (dy && !dx && horiz) face((uint8_t)(dy < 0 ? NORTH : SOUTH));
    }
    /* Doorways: an explicit result, never the redraw flag. */
    if ((x < 8 || x > 248) && p->y >= 69 && p->y <= 91) {
        if (cross(x < 8 ? WEST : EAST)) return;
    }
    if ((y < 8 || y > 152) && p->x >= 117 && p->x <= 139) {
        if (cross(y < 8 ? NORTH : SOUTH)) return;
    }
    /* Resolve one axis at a time so the player slides along walls. A
       diagonal step moves a single axis: two pixels, the same length as
       a cardinal step, alternating between the axes, with the other axis
       taking over when the first is blocked so sliding keeps full speed. */
    bool moved = false;
    if (dx && dy) {
        if (stride) {
            stride = 0;
            if (can_stand(p->room, p->x, p->y + dy)) {
                p->y = (uint8_t)(p->y + dy);
                moved = true;
            } else if (can_stand(p->room, p->x + dx, p->y)) {
                p->x = (uint8_t)(p->x + dx);
                moved = true;
            }
        } else {
            stride = 1;
            if (can_stand(p->room, p->x + dx, p->y)) {
                p->x = (uint8_t)(p->x + dx);
                moved = true;
            } else if (can_stand(p->room, p->x, p->y + dy)) {
                p->y = (uint8_t)(p->y + dy);
                moved = true;
            }
        }
    } else {
        stride = 0;
        if (dx && can_stand(p->room, p->x + dx, p->y)) {
            p->x = (uint8_t)(p->x + dx);
            moved = true;
        }
        if (dy && can_stand(p->room, p->x, p->y + dy)) {
            p->y = (uint8_t)(p->y + dy);
            moved = true;
        }
    }
    /* The walk cycle advances only with real movement; standing against
       a wall or releasing every key returns to the idle pose. */
    if (moved) {
        game.redraw = MOTION;
        ++game.walk;
    } else game.walk = 0;
}

void new_game(void) {
    game.p = (Player){ .room = BEACH, .x = 40, .y = 80, .hp = 20, .stock = {2, 1} };
    game.facing = SOUTH;
    game.walk = 0;
    stride = 0;
    game.shoal_step = 0;
    screen(FIELD);
}
