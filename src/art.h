#ifndef ART_H
#define ART_H

#include <stdint.h>

/* Both GraphX formats use these indices directly. Plain sprites use
   '.' for transparency, RLET sprites encode gaps as skip counts. */
enum Color {
    INK = 'A', NIGHT, BLUE, DENIM, HAZE, LILAC,   /* A-F */
    FOAM, IVORY, SUN, GOLD, ORANGE, RED,          /* G-L */
    WINE, PLUM, DUSK, ROSE, PEACH,                /* M-Q */
    DEEP, SEA, SURF, MINT,                        /* R-U */
    PINE, LEAF, BUD, BARK, SAND                   /* V-Z */
};

enum Art {
    HERO, LIGHT, STONE, FIR, GEM, HOME, LAMP, SIGN, MOTH, MAIL, WELL, BOX,
    CHIME, CRAB, DEER, SQUID, HERON, DRAGON,
    /* Phase 4: south idle stays the original HERO frame and WALK_S is
       its stride frame. The side and back pairs keep the hood, scarf
       and lantern of the original sprite. */
    WALK_S, HERO_N, WALK_N, HERO_W, WALK_W, HERO_E, WALK_E,
    /* Phase 12: Morrow's shore-bird portrait is appended after every
       existing id so the five contiguous keeper sprites (CRAB..DRAGON)
       and all hero frames keep their numeric values. */
    GLASSBIRD, ART_COUNT
};
void art_init(void);
void sprite(uint8_t id, int x, uint8_t y, uint8_t scale);

#endif
