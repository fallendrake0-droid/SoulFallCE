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
    CHIME, CRAB, DEER, SQUID, HERON, DRAGON, ART_COUNT
};
void art_init(void);
void sprite(uint8_t id, int x, uint8_t y, uint8_t scale);

#endif
