#include <stddef.h>
#include "game.h"
#include "art.h"
#include "battle.h"
#include "archive.h"

/* Newline separates authored lines. Form feed advances to another page
   without another pointer, an allocation, or a run-time word-wrap pass.
   Phase 17: board_text() selects the same originals plus state
   variants — completed work is re-described, nothing is removed. */
static const char *const boards[] = {
    "Arrows to walk. 2nd to talk.\nCLEAR opens your pack and save.\nFind the east arrow to leave.",
    "Try ACT and read the keeper.\nWhen all pips glow, try MERCY.\fIn a squall, move your gold soul\nbetween the red sparks.\nYou only need to outlast them.",
    "Two notes lift the north gate.\nEast: Nib in Ink Grotto.\nSouth: Briar in Bellwood.",
    "To wake a tree, ring in order:\nRain, then Bud, then Flower.\nLook for R, B and F.",
    "The lens in the north chest\nmakes a lamp burn hotter.\nChange charms in the pause menu.",
    "A sailor carved these words:\n'Gale still waits on this stair.\nNobody told her the war is over.'",
    /* Index 6 is Bell Crown, which has no sign; Glass Shoal (7) does.
       Phase 13: the sign now carries the Glass Song clue — the order,
       the Tideglass and the three Echoes — across its two pages. The
       clue stays byte-identical while prerequisites are unmet. */
    [SHOAL] = "The pools hold what the tide\nforgot. Morrow keeps them.\nTwo pools and one pale shore.\f"
              "Keel first. Then Lantern.\nDawn is last. Wear Tideglass\nand let every Echo answer."
};

/* Phase 17: state-aware sign text as data — one row per state,
   tested in order, falling back to the established fresh boards[]. */
static const char *board_text(void) {
    enum { CLBIT, CLANY, BRANCH, TUNE, PROG };
    static const struct {
        uint8_t room, test, arg;
        const char *text;
    } tab[] = {
        {LOCKS,  CLBIT,  BIT(CLACK),  "East gate stands open."},
        {QUAY,   BRANCH, 0,           "North gate is open."},
        {QUAY,   CLANY,  BIT(BRIAR) | BIT(NIB),
                                          "One note still rings."},
        {WOOD,   TUNE,   3,           "All three notes sung."},
        {GROTTO, PROG,   BIT(GROTTO), "Chest stands open."},
        {STAIR,  CLBIT,  BIT(GALE),   "Gale's watch ends."}
    };
    const Player *p = &game.p;
    if (p->room >= ROOM_COUNT) return NULL;
    for (unsigned i = 0; i < sizeof tab / sizeof tab[0]; ++i) {
        const char *text = tab[i].text;
        if (p->room != tab[i].room) continue;
        switch (tab[i].test) {
        case CLBIT:  if (p->cleared & tab[i].arg) return text; break;
        case CLANY:  if (p->cleared & tab[i].arg) return text; break;
        case BRANCH: if ((p->cleared & BRANCHES) == BRANCHES) return text; break;
        case TUNE:   if (p->tune == tab[i].arg) return text; break;
        default:     if (p->progress & tab[i].arg) return text; break;
        }
    }
    return boards[p->room];
}

void begin_text(const char *script) {
    Dialogue *t = &game.talk;
    t->page = script;
    /* Phase 17: a follow-up page belongs to the page that was just
       begun, never to the one it replaces. */
    t->more = NULL;
    t->length = 0;
    while (t->length < UINT8_MAX && script[t->length] && script[t->length] != '\f')
        ++t->length;
    t->shown = game.settings & INSTANT ? t->length : 0;
    game.redraw = FULL;
}

bool step_text(uint8_t press) {
    Dialogue *t = &game.talk;
    if (t->shown < t->length) {
        if ((press & OK) || t->length - t->shown <= 2) t->shown = t->length;
        else t->shown += 2;
        game.redraw = MOTION;
    } else if (press & OK) {
        const char *next = t->page + t->length;
        /* Form-feed pages come first; the conditional follow-up page
           (Phase 17) pops only when the authored script itself is
           over, and begin_text clears it for the next exchange. */
        if (*next) {
            /* Advancing an authored page must not swallow a pending
               follow-up: begin_text clears the field on purpose. */
            const char *more = t->more;
            /* At the counter limit the next byte need not be a separator. */
            begin_text(*next == '\f' ? next + 1 : next);
            t->more = more;
        } else if (t->more) {
            next = t->more;
            t->more = NULL;
            begin_text(next);
        } else return true;
    }
    return false;
}

static void say(const char *name, uint8_t face, const char *script) {
    screen(TALK);
    game.talk.speaker = name;
    game.talk.face = face;
    game.talk.choice = PLAIN;
    begin_text(script);
}

static void lamp(const char *script) {
    say("Your lamp", LIGHT, script);
}

void introduction(void) {
    lamp("Last night, the Tide Bell cracked.\nIts voice fell out of the sky.\nYou caught it in a little lamp.\fThe sea has swallowed the morning.\nTake the voice back to the tower.\nStart east, past Pip the moth.");
}

static void mail(void) {
    if (game.p.letter == UNSENT) {
        say("Pip", MOTH, "Your lamp is dry on the inside!\nTake my letter to Fen in town?\nMy wings won't do another trip.");
        game.talk.choice = LETTER;
    } else if (game.p.letter == CARRIED) {
        say("Pip", MOTH, "Fen wears a green cap.\nIt used to be my whole tent.");
    } else {
        say("Pip", MOTH, "A reply! In a bottle!\nIt's a drawing of two tents.");
    }
}

static void postmaster(void) {
    const char *line;
    if (game.p.letter == CARRIED) {
        line = "'Dear Dad, I made it ashore.'\nThat's all it says.\nThat's all I needed.\fTake my Shell charm.\nIt takes one sting out of a hit.\nHere. I've tied it on.";
        game.p.letter = DELIVERED;
        game.p.charm = SHELL;
    } else if (game.p.letter == DELIVERED) {
        line = "Do you think a moth would like\na house with a lighthouse view?";
    } else {
        line = "I've written to every ship.\nNobody's seen my little Pip.\nDid you check the beach?";
    }
    say("Fen", MAIL, line);
    /* Phase 17: Fen's harbour is the Lantern memory's home — he says
       so once the letter has arrived and the lamp is remembered. */
    if (game.p.letter == DELIVERED && (game.p.progress & MEMORY_LANTERN))
        game.talk.more = "The harbour lamp burns.";
}

static void chest(void) {
    /* Only the four cache rooms hold a chest; a direct call with any
       other room must not set a progress bit that is not a cache bit
       (Phase 15: fail safe before computing BIT(room)). */
    if (game.p.room >= ROOM_COUNT || !(CACHE_ROOMS & (uint8_t)BIT(game.p.room))) {
        lamp("There is no chest here.");
        return;
    }
    uint8_t bit = (uint8_t)BIT(game.p.room);
    if (game.p.progress & bit) {
        lamp("Only crumbs and salt.");
        return;
    }
    game.p.progress |= bit;
    if (game.p.room == GROTTO) {
        game.p.charm = LENS;
        lamp("You fit the Lens to your lamp.\nFIGHT now deals 2 more damage.");
    } else if (game.p.room == BEACH) {
        game.p.stock[BUN] += 2;
        lamp("Two brine buns!\nThe little salt curls are intact.");
    } else {
        ++game.p.stock[TEA];
        lamp("You stow a flask of glow tea.\nA tiny sun swims inside.");
    }

}

static void chime(uint8_t tile) {
    static const char *const notes[] = {
        "Rain. A drop on a leaf.\nTwo notes left.",
        "Bud. A small green fist.\nOne more.",
        "Flower! The antlers stir.\nSpeak to Briar in the south."
    };
    if (game.p.tune == 3) lamp("All three notes hum together.");
    else if (tile - RAIN == game.p.tune) lamp(notes[game.p.tune++]);
    else {
        game.p.tune = 0;
        lamp("A sour note. The bells reset.\nThe sign holds the order.");
    }
}

static void keeper(uint8_t id) {
    if (game.p.spared & BIT(id)) {
        say(keeper_names[id], keeper_sprite(id), enemies[id].after);
        /* Phase 17: one conditional follow-up per keeper, keyed to the
           milestone that belongs to that character. Reading it again
           never grants anything; without the milestone only the
           established page one shows. */
        static const char *const more[KEEPERS] = {
            "Four locks counted.",
            "Three voices hum.",
            "You carried dawn.",
            "Mail boat went.",
            "Keel's light rides.",
            "Pools sing back."
        };
        bool ctx = false;
        switch (id) {
        case CLACK:  ctx = journal_cache_count(&game.p) == 4; break;
        case BRIAR:  ctx = journal_memory_count(&game.p) == 3; break;
        case NIB:    ctx = (game.p.progress & MEMORY_DAWN) != 0; break;
        case GALE:   ctx = game.p.letter == DELIVERED; break;
        case VESPER: ctx = (game.p.progress & MEMORY_KEEL) != 0; break;
        case MORROW: ctx = (game.p.progress & SHOAL_RESONANCE) != 0; break;
        default:     break;
        }
        if (ctx) game.talk.more = more[id];
    } else if (game.p.cleared & BIT(id)) {
        /* Phase 17: a stone for each keeper — short, elegiac, and
           never worded as a reconciliation. The single old line stays
           as the fail-safe for an id outside the table. */
        static const char *const stones[KEEPERS] = {
            "Clack still counts.",
            "Bell is silent.",
            "Ink is dry.",
            "Watch is over.",
            "Stars are out.",
            "Glass bird sleeps."
        };
        lamp(id < KEEPERS ? stones[id] : "A cold stone.\nIt used to know a song.");
    } else if (id == BRIAR && game.p.tune != 3) {
        lamp("A deer sleeps under a bell tree.\nThree chimes to wake it.\nRead the northern sign.");
    } else battle_start(id);
}

/* One short discovery page per fragment, then a single line when it is
   already part of the player. Re-interacting grants nothing twice: the
   flag is tested before it is ever set. */
static void memory(void) {
    uint8_t bit = room_memory_bit(game.p.room);
    if (!bit) {
        say("Memory", CHIME, "The echo slips through.");
        return;
    }
    if (game.p.progress & bit) {
        say("Memory", CHIME, "The echo is part of you now.");
        return;
    }
    game.p.progress |= bit;
    if (game.p.room == BEACH)
        say("Memory", CHIME, "Under the wet sand, a keel.\n"
                             "A ship that never sailed home.\n"
                             "Someone sang it down to sleep.");
    else if (game.p.room == QUAY)
        say("Memory", CHIME, "The harbor lamp remembers\n"
                             "the night it burned for a boat\n"
                             "that never came back.");
    else
        say("Memory", CHIME, "Ink pools hold the morning.\n"
                             "The dawn you never saw\n"
                             "is still down here, waiting.");

}

/* Phase 13: one Glass Song station interaction. Prerequisites fail
   closed with an explanation and keep the transient sequence at zero;
   a wrong station scatters the note back to Keel without touching any
   Player byte; only Keel -> Lantern -> Dawn, with all three Echoes
   carried and Tideglass worn, completes the song — exactly once, for
   a permanent +2 maximum HP restored immediately. Morrow's state is
   never read, and the message never suggests it matters. */
static void resonance(uint8_t tile) {
    if (game.p.progress & SHOAL_RESONANCE) {
        lamp("All three answer together.\nThe shore keeps the song.");
        return;
    }
    if ((game.p.progress & MEMORY_FLAGS) != MEMORY_FLAGS) {
        game.shoal_step = 0;
        lamp("The glass stays quiet.\nCarry all three Echoes.");
        return;
    }
    if (game.p.charm != TIDEGLASS) {
        game.shoal_step = 0;
        lamp("The glass needs a clear eye.\nWear Tideglass, then sing.");
        return;
    }
    if (game.shoal_step > 2) game.shoal_step = 0; /* never index it */
    uint8_t want = tile == POOL_KEEL ? 0 : tile == POOL_LANTERN ? 1 : 2;
    if (want != game.shoal_step) {
        game.shoal_step = 0;
        lamp("The note scatters.\nBegin again at Keel Pool.");
        return;
    }
    if (want < 2) {
        ++game.shoal_step;
        lamp(want ? "Lantern answers.\nDawn is last." : "Keel hums low.\nNow Lantern.");
        return;
    }
    /* Dawn at step two: the song completes, once, forever. */
    game.p.progress |= SHOAL_RESONANCE;
    unsigned gained = (unsigned)game.p.hp + 2;
    uint8_t cap = max_hp(&game.p); /* now includes the +2 */
    game.p.hp = gained > cap ? cap : (uint8_t)gained;
    game.shoal_step = 0;
    say("Glass Song", CHIME,
        "Keel, Lantern, Dawn -\nthe three answer as one.\nYour light burns brighter.");
}

void interact(uint8_t tile) {
    switch (tile) {
    case EMPTY: lamp("Walk near a spark, then press 2nd."); break;
    case MEMORY: memory(); break;
    case PIP: mail(); break;
    case FEN: postmaster(); break;
    case CACHE: chest(); break;
    case BOARD: {
        /* boards[CROWN] is a designated hole (Bell Crown has no sign);
           a direct call must not dereference it (Phase 15). Phase 17:
           the same hole now flows through the state-aware selector. */
        const char *sign = board_text();
        if (sign) say("Driftwood sign", SIGN, sign);
        else lamp("Nothing to read here.");
        break;
    }
    case SPRING:
        heal(30);
        say("Warm spring", WELL, "A bubble bursts on your nose.\nYour HP is full.");
        break;
    case RAIN: case BUDDING: case FLOWER: chime(tile); break;
    case POOL_KEEL: case POOL_LANTERN: case SHORE_DAWN: resonance(tile); break;
    case KEEPER: {
        uint8_t k = game.p.room < ROOM_COUNT ? rooms[game.p.room].keeper : KEEPERS;
        if (k < KEEPERS) keeper(k);
        else lamp("No one is here.");
        break;
    }
    case BELL:
        /* The Tide Bell exists only in Bell Crown; a direct call
           elsewhere must never open the final choice (Phase 15). */
        if (game.p.room != CROWN) lamp("There is no bell here.");
        else if (!(game.p.cleared & BIT(VESPER))) lamp("Vesper holds the rope.");
        else {
            say("Tide Bell", CHIME, "Return my voice and call the sun.\nOr light the tower and stay here\nto guide the boats by night.");
            game.talk.choice = FINAL;
        }
        break;
    default: /* An open door is handled by world_step. */
        if (game.p.room == QUAY) lamp("Two voices open this lock.\nFind Briar south and Nib east.");
        /* Each gated doorway names its own keeper: Bell Crown's east
           landing waits on Vesper, never on Gale (Phase 15 fix). */
        else if (game.p.room == CROWN) lamp("Vesper bars the east landing.");
        else lamp(game.p.room == LOCKS ? "Clack holds the key." : "Gale bars the stair.");
        break;
    }
}

void talk_step(uint8_t press) {
    uint8_t choice = game.talk.choice;
    if (choice && game.talk.shown == game.talk.length) {
        if (press & BACK) { screen(FIELD); return; }
        if (select_row(press)) return;
    }
    if (!step_text(press)) return;
    if (choice == LETTER) {
        if (!game.row) game.p.letter = CARRIED;
        say("Pip", MOTH, game.row ? "I'll keep it above the foam." : "Careful of the ink.\nIt's blackberry.");
    } else if (choice == FINAL) {
        /* Stay always watches; ringing prefers Tidelight when every one
           of its seven preconditions holds, then Daybreak when every
           one of its five holds, then the fifth ending when all three
           memories were found and every story keeper was spared;
           otherwise the original four outcomes are unchanged.
           The story keeper tests read STORY_KEEPERS (the five
           original bits) so the optional Morrow spare can neither
           block nor change any of the six older endings; only the
           Tidelight branch ever asks for Morrow and the resonance. */
        uint8_t story = (uint8_t)(game.p.spared & STORY_KEEPERS);
        if (game.row) game.ending = WATCH;
        else if (tidelight_ready(&game.p)) game.ending = TIDELIGHT;
        else if (daybreak_ready(&game.p)) game.ending = DAYBREAK;
        else if ((game.p.progress & MEMORY_FLAGS) == MEMORY_FLAGS &&
                 story == STORY_KEEPERS) game.ending = REMEMBRANCE;
        else if (story == STORY_KEEPERS) game.ending = CHORUS;
        else if (!story) game.ending = SILENCE;
        else game.ending = ECHO;
        /* Record the ending in the archive before the ending screen
           exists: no player checkpoint is written here, and a failed
           write sets no bit in memory, so the screen can honestly offer
           DEL to retry and 2nd or CLEAR to leave without claiming the
           ending was archived. */
        game.end_origin = END_LIVE;
        game.end_stored = archive_record(game.ending, &game.archive_mask);
        if (game.end_stored)
            game.archive_status = archive_load(&game.archive_mask);
        screen(ENDING);
    } else screen(FIELD);
}
