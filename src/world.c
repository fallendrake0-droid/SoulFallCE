#include "game.h"
#include "world.h"

#define PATCH(k,x,y,w,h) { k, ((y) << 4) | (x), ((h) << 4) | (w) }
#define AT(k,x,y) PATCH(k,x,y,1,1)
#define END {0,0,0}

static const Stamp beach[] = {
    PATCH(WATER,0,0,2,3), PATCH(WATER,0,7,3,3), AT(ROCK,3,8),
    PATCH(ROCK,4,0,3,1), PATCH(TREES,12,0,3,2), AT(TREES,14,2),
    PATCH(ROCK,9,7,2,3), AT(ROCK,11,9), PATCH(TREES,15,8,1,2),
    AT(BOARD,5,3), AT(PIP,8,5), AT(CACHE,13,7), END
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
    AT(BOARD,6,7), AT(FEN,5,3), AT(SPRING,10,5), END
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
    AT(BOARD,4,5), AT(CACHE,11,1), AT(KEEPER,12,6), END
};
static const Stamp stair[] = {
    PATCH(ROCK,0,0,4,3), PATCH(ROCK,12,0,4,3), PATCH(WATER,0,3,2,7),
    PATCH(WATER,14,3,2,7), PATCH(WATER,2,6,4,1), PATCH(WATER,10,6,4,1),
    AT(COLUMN,6,1), AT(COLUMN,9,1), AT(COLUMN,6,8), AT(COLUMN,9,8),
    AT(BOARD,4,4), AT(CACHE,12,4), AT(KEEPER,8,3), END
};
static const Stamp crown[] = {
    PATCH(WATER,0,0,3,10), PATCH(WATER,13,0,3,10),
    PATCH(CRYSTALS,3,0,2,2), PATCH(CRYSTALS,11,0,2,2),
    AT(COLUMN,5,3), AT(COLUMN,10,3), AT(COLUMN,5,7), AT(COLUMN,10,7),
    AT(BELL,7,1), AT(KEEPER,8,5), END
};

const Room rooms[ROOM_COUNT] = {
    /*                               West    East    North   South */
    {"Wreck Beach", beach,       {SEALED, LOCKS,  SEALED, SEALED}, KEEPERS},
    {"Salt Locks",  locks,       {BEACH,  QUAY,   SEALED, SEALED}, CLACK},
    {"Lamplow",     quay,        {LOCKS,  GROTTO, STAIR,  WOOD},   KEEPERS},
    {"Bellwood",    wood,        {SEALED, SEALED, QUAY,   SEALED}, BRIAR},
    {"Ink Grotto",  grotto,      {QUAY,   SEALED, SEALED, SEALED}, NIB},
    {"Wind Stair",  stair,       {SEALED, SEALED, CROWN,  QUAY},   GALE},
    {"Bell Crown",  crown,       {SEALED, SEALED, SEALED, STAIR},  VESPER}
};

const char *const keeper_names[] = {"Clack", "Briar", "Nib", "Gale", "Vesper"};
const char *const item_names[] = {"Brine bun  +9", "Glow tea  +18"};
const char *const charms[] = {"No charm", "Shell  -1 damage", "Lens  +2 attack"};

uint8_t count_bits(uint8_t bits) {
    uint8_t n = 0;
    while (bits) {
        bits &= bits - 1;
        ++n;
    }
    return n;
}

uint8_t max_hp(const Player *p) {
    return 20 + 2 * count_bits(p->cleared);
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

void switch_charm(void) {
    uint8_t next = game.p.charm + 1;
    if (next == SHELL && game.p.letter != DELIVERED) ++next;
    if (next == LENS && !(game.p.caches & BIT(GROTTO))) ++next;
    game.p.charm = next > LENS ? NONE : next;
}

bool can_stand(uint8_t room, int x, int y) {
    if (room >= ROOM_COUNT || x < 8 || x > 248 || y < 8 || y > 152) return false;
    /* A 10x10 footprint. Subtracting in unsigned arithmetic tests the
       lower and upper edges together, including near the left/top walls. */
    for (const Stamp *s = rooms[room].map; s->kind; ++s) {
        if ((unsigned)(x + 4 - TILE_X(s)) < (unsigned)(TILE_W(s) + 9) &&
            (unsigned)(y + 4 - TILE_Y(s)) < (unsigned)(TILE_H(s) + 9)) return false;
    }
    return true;
}

bool locked(uint8_t dir) {
    uint8_t done = game.p.cleared;
    return (dir == EAST && game.p.room == LOCKS && !(done & BIT(CLACK))) ||
           (dir == NORTH && ((game.p.room == QUAY && (done & BRANCHES) != BRANCHES) ||
                            (game.p.room == STAIR && !(done & BIT(GALE)))));
}

static void cross(uint8_t dir) {
    Player *p = &game.p;
    uint8_t next = rooms[p->room].exit[dir];
    if (next == SEALED || locked(dir)) return;
    /* The paired, two-tile openings line up exactly. Keep the other axis. */
    p->room = next;
    if (dir <= EAST) p->x = dir == WEST ? 248 : 8;
    else p->y = dir == NORTH ? 152 : 8;
    screen(FIELD);
}

uint8_t nearby(void) {
    const Player *p = &game.p;
    const Room *r = &rooms[p->room];
    int best = 32;
    uint8_t kind = EMPTY;
    for (const Stamp *s = r->map; s->kind; ++s) {
        if (s->kind < BOARD) continue;
        int dx = p->x - TILE_X(s) - 8, dy = p->y - TILE_Y(s) - 8;
        if (dx < 0) dx = -dx;
        if (dy < 0) dy = -dy;
        if (dx <= 23 && dy <= 23 && dx + dy < best) {
            kind = s->kind;
            best = dx + dy;
        }
    }
    if (kind) return kind;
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
    static const char *const names[] = {"Read", "Pip", "Fen", "Rest", "Chest", "Rain", "Bud", "Flower"};
    if (tile >= EXIT_W) {
        uint8_t dir = tile - EXIT_W;
        return locked(dir) ? "Locked gate" : rooms[rooms[game.p.room].exit[dir]].name;
    }
    if (tile == KEEPER) return keeper_names[rooms[game.p.room].keeper];
    if (tile == BELL) return "Tide Bell";
    return tile >= BOARD ? names[tile - BOARD] : "Inspect";
}

const char *objective(void) {
    switch (game.p.room) {
    case BEACH: return "East to the locks";
    case LOCKS: return locked(EAST) ? "Meet Clack" : "East to Lamplow";
    case QUAY:
        if (!(game.p.cleared & BIT(BRIAR))) return "South: Bellwood";
        if (!(game.p.cleared & BIT(NIB))) return "East: Ink Grotto";
        return "North: Wind Stair";
    case WOOD:
        if (!game.p.tune) return "Read the sign";
        if (game.p.tune < 3) return game.p.tune == 1 ? "Ring Bud" : "Ring Flower";
        return game.p.cleared & BIT(BRIAR) ? "North to town" : "Wake Briar";
    case GROTTO: return game.p.cleared & BIT(NIB) ? "West to town" : "Find Nib";
    case STAIR: return locked(NORTH) ? "Meet Gale" : "Climb north";
    default: return game.p.cleared & BIT(VESPER) ? "Touch the Bell" : "Face Vesper";
    }
}

void world_step(uint8_t keys, uint8_t press) {
    Player *p = &game.p;
    if (press & OK) {
        uint8_t tile = nearby();
        if (tile >= EXIT_W && !locked(tile - EXIT_W)) cross(tile - EXIT_W);
        else interact(tile);
        return;
    }
    if (!(keys & (LEFT | RIGHT | UP | DOWN))) return;
    int x = p->x + (keys & RIGHT ? 2 : 0) - (keys & LEFT ? 2 : 0);
    int y = p->y + (keys & DOWN ? 2 : 0) - (keys & UP ? 2 : 0);
    if ((x < 8 || x > 248) && p->y >= 69 && p->y <= 91) {
        cross(x < 8 ? WEST : EAST);
        if (game.redraw) return;
    }
    if ((y < 8 || y > 152) && p->x >= 117 && p->x <= 139) {
        cross(y < 8 ? NORTH : SOUTH);
        if (game.redraw) return;
    }
    /* Resolve one axis at a time so the player slides along walls. */
    if (x != p->x && can_stand(p->room, x, p->y)) {
        p->x = (uint8_t)x;
        game.redraw = MOTION;
    }
    if (y != p->y && can_stand(p->room, p->x, y)) {
        p->y = (uint8_t)y;
        game.redraw = MOTION;
    }
}

void new_game(void) {
    game.p = (Player){ .room = BEACH, .x = 40, .y = 80, .hp = 20, .stock = {2, 1} };
    screen(FIELD);
}
