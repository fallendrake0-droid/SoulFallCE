#include "battle.h"

/* Low bit first: 0 = first ACT, 1 = second. Hints and replies are indexed
   by trust, not by turn, so a player can always recover from a wrong guess. */
const Enemy enemies[KEEPERS] = {
    [CLACK] = {
        21, 3, 2, 2,
        "Toll's six shells! Wait. Five?",
        {"Count", "Return shell"},
        {"He keeps losing count.", "One shell rolled to your feet."},
        {"One, two, three, four ... five?", "Six! Toll paid. By me, I guess."},
        "Hands off till I've counted!",
        "Clack stamps your lamp: PAID.",
        "The gate swings on an empty claw.",
        "One, two ... Fancy a job here?"
    },
    [BRIAR] = {
        25, 3, 2, 1,
        "Hush. My antlers are ringing.",
        {"Untangle", "Bow"},
        {"A deer bows before a stranger.", "Bells snag in the lower twigs."},
        {"Briar bows low in return.", "The bells fall into your hands."},
        "Those antlers are out of reach.",
        "Briar lends you the low note.",
        "A low note cracks out of the wood.",
        "If I sneeze now, nobody wakes up!"
    },
    [NIB] = {
        26, 4, 2, 2,
        "Stay still. I'm drawing tomorrow.",
        {"Pose", "Add sun"},
        {"The painter needs a model.", "The sky is missing something."},
        {"Perfect! Now for the sky ...", "That yellow circle. I remember!"},
        "Smudged! And on my good side.",
        "Nib paints you a high note.",
        "The ink dries around a high note.",
        "I painted your shadow a friend."
    },
    [GALE] = {
        36, 4, 3, 5,
        "No boats past the watch! Orders!",
        {"Fold flag", "Salute"},
        {"The watch expects a salute.", "The war flag still flies.", "Salute the end of her watch."},
        {"Gale stands a little taller.", "It's over? Did we win?", "At ease. At long, long ease."},
        "Out of step, sailor! Again!",
        "Gale opens her wings and the way.",
        "A white feather lands on the stair.",
        "I can sleep through the sunrise."
    },
    [VESPER] = {
        49, 5, 3, 6,
        "Dawn will take my stars away.",
        {"Listen", "Sing"},
        {"Listen to the tower breathe.", "Sing back the missing voice.", "A duet needs one last note."},
        {"I guard every light lost at sea.", "That song ... from my first dawn.", "Maybe they'll shine in the day."},
        "The tower swallows your tune.",
        "Vesper lets go of the bell rope.",
        "Starlight drains out of the tower.",
        "Whatever you choose, little light,\nI will remember the boats."
    },
    /* Phase 12: Morrow, the optional Shoal Warden beyond Bell Crown.
       Order 0b010 = the correct ACT rows are Trace, Share light,
       Trace. The steps and text reuse the existing three-step ACT
       structure; hp sits just under Vesper's for a late optional
       fight, and the dodge patterns are existing ones. */
    [MORROW] = {
        44, 5, 3, 2,
        "Two glass pools. One shore.",
        {"Trace pool", "Share light"},
        {"Put a finger to the glass pool.",
         "The pool keeps the trace. Share light.",
         "Morrow holds your light. Trace again."},
        {"Morrow leans over the traced line.",
         "Your light stays in the glass.",
         "Morrow writes a name in the water."},
        "The glass clouds where you touched.",
        "Morrow closes the pools like books.",
        "The glass bird breaks into ripples.",
        "The pools remember your light."
    }
};
