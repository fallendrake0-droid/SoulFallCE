# SoulFallCE Field Journal

**Phase 7** adds a read-only **Field Journal** to the pause → map route;
**Phase 8** keeps the route and every Phase 7 guarantee and adds a compact
**Echoes** block; **Phase 12** keeps every field and tightens the keeper
column to six one-line rows. It summarises the live adventure — current
room and objective, Pip's letter, the Bellwood chimes, the four treasure
caches, the three memory echoes, the two charms, the pack, HP and all
six keepers — straight from the twelve-byte `Player` and the world
tables. Nothing about the eight-room world, the seven endings, the ending
archive, the checkpoints, the battle system, the movement or the world
map changes.

**Phase 17 note.** The journal's keeper rows, cache totals and Echo counts are unchanged; the new keeper follow-up lines live only in dialogue, and the counts they reference are the same ones this journal already displays.

All numbers below come from the Debian host build. **No physical
calculator and no TI-OS ROM were used**; see the unverified list at the
end.

## How to open and close the journal

1. While **exploring the field**, press `CLEAR` to open the pause menu.
2. Choose **Map** and press `2nd`/`ENTER` — the existing **WORLD MAP**
   opens, exactly as in Phase 5.
3. Press `2nd`/`ENTER` **on the map** to open the **FIELD JOURNAL**.
4. Press `DEL` or `CLEAR` **in the journal** to return to the map.
5. Press `DEL` or `CLEAR` **on the map** to return to the pause menu
   with **Map** still selected.
6. Choose **Resume** to continue playing.

The map footer advertises the new control
(`2nd: journal    DEL or CLEAR: pause`); the journal footer says how to
leave (`DEL or CLEAR: return to map`). The pause menu itself is
unchanged — still six rows, no journal row. There is **no other way
in**: the journal rejects any attempt to open it from the title, a
dialogue pause, a battle pause or the Engine-test pause, and the title
clears the pause chain so a stale resume target cannot resurrect it.

## What the journal shows

Two columns inside the standard night-sky panel, under the heading
`FIELD JOURNAL`:

**Header.** The current room's full name from `rooms[game.p.room].name`
and the live objective from `objective()` — the same function the map
and the pause hint use, so it can never disagree with the rest of the
game.

**Left column** (label at x44, value at x104, ten pixels apart):

| Row | Source | Values |
| --- | --- | --- |
| Letter | `player.letter` | `Not carried` (`UNSENT`), `Carried` (`CARRIED`), `Delivered` (`DELIVERED`) |
| Chimes | `player.tune` | `0/3` … `3/3` — the Rain, Bud and Flower puzzle in its required order; a wrong note resets the real counter, and the journal shows the real counter |
| Caches | `player.progress` ∩ `CACHE_ROOMS` | `0/4` … `4/4`, then one line per cache room — **Beach, Locks, Grotto, Stair** — reading `found` (mint) or `missing` (wine) |
| Shell | `player.letter` | `unlocked` exactly when Fen has the letter (`DELIVERED`), else `locked` |
| Lens | `player.progress` bit `BIT(GROTTO)` | `unlocked` exactly with the Ink Grotto cache, else `locked` |
| Charm | `player.charm` | `None`, `Shell` or `Lens` — the **currently equipped** charm, in gold |
| Pack | `player.stock[BUN]`, `player.stock[TEA]` | live Brine bun and Glow tea counts |
| HP | `player.hp`, `max_hp()` | current and maximum, from the same `max_hp()` the battle HUD uses |

**Right column (Phase 12 layout).** All six keepers — Clack, Briar,
Nib, Gale, Vesper and the optional Morrow — each on **one compact
line**: the name at the left of the column (x196) and the state word
right-aligned to x280 with `gfx_GetStringWidth()`, so long names and
long words can never collide. The rows sit at y78, 89, 100, 111, 122
and 133 (11-pixel pitch, last row ending at y141), leaving the Echoes
block at y158 exactly where it was. The state derives from the same
`cleared` and `spared` bitmasks as before:

| Player flags | Journal word | Colour |
| --- | --- | --- |
| not in `cleared` | **Open** | wine |
| in `cleared`, not in `spared` | **Down** | gold |
| in `spared` | **Free** | mint |

A spared keeper is also cleared, so the spared test is applied first.
There is no fourth state and no duplicate copy of any flag; an
out-of-range keeper id draws no state at all.

**Echoes (Phase 8).** Below the keeper statuses, a compact block fills
the quiet band at y158..192 on the right-hand side (x196..281):

| Line | Source | Values |
| --- | --- | --- |
| `Echoes` (LILAC) + count (IVORY at x247) | `journal_memory_count()` | `0/3` … `3/3` |
| `Keel` (IVORY) + status at x231 | `player.progress` ∩ `MEMORY_KEEL` | `found` (mint) or `missing` (wine) |
| `Lantern` (IVORY) + status on the indented line below (x200) | `player.progress` ∩ `MEMORY_LANTERN` | `found` / `missing` |
| `Dawn` (IVORY) + status at x231 | `player.progress` ∩ `MEMORY_DAWN` | `found` / `missing` |

`Lantern` is the longest name, so its status sits on the line beneath
it — that is what keeps `missing` inside the panel without touching
the keepers above, the divider below or the gutter to the left. The
count only ever counts `MEMORY_FLAGS`, so the four-cache total on the
left can never be inflated by echoes (and vice versa); all eight
combinations render the exact labels. Like everything else in the
journal it is recomputed from the live `Player` on every open — no
second copy, no checkpoint, no writes.

## Pure helpers

`world.c` exposes three small pure functions used by the journal and
its tests:

```c
enum JournalKeeperState {
    JOURNAL_UNKNOWN, JOURNAL_UNRESOLVED, JOURNAL_DEFEATED, JOURNAL_SPARED
};
uint8_t journal_keeper_state(const Player *player, uint8_t keeper);
uint8_t journal_cache_count(const Player *player);
uint8_t journal_memory_count(const Player *player);
```

They never modify the game or the player, never allocate, and fail
safely on a NULL player or an out-of-range keeper id. The cache count
is a popcount of `player.progress & CACHE_ROOMS` — bits outside
`CACHE_ROOMS` (including every echo bit) can never inflate it. The
memory count is a popcount of `player.progress & MEMORY_FLAGS` — cache
bits can never inflate it either.

## Why the journal is read-only — and needs no save

Opening, viewing and closing the journal changes **no byte of
`Player`**: not the room, coordinates, HP, inventory, keeper flags,
cache flags, echo flags, letter, chime progress or charm. It writes no checkpoint,
touches no ending-archive AppVar and creates no new AppVar. The display
is computed from the live `Player` every time the screen is drawn, so
it always shows the current state — never a stale snapshot — and the
closed journal costs nothing: no timers, no redraws, no file I/O, no
per-frame work of any kind.

Because it stores nothing, the journal needs **no separate save
file**. It is a view, like the world map.

## Why the save and archive formats are unchanged

Phase 8 renames one field and widens one mask — nothing else:

- `sizeof(Player)` stays **12 bytes**, every field offset is unchanged,
  and `SAVE_VERSION` stays **1**. The byte-8 field is now called
  `progress` at the source level (it was `caches`); its cache bits keep
  their meaning and the three echo bits live in the same byte. The same
  `SFCEVA`/`SFCEVB` checkpoints written by 1.0 through 7.2 load as
  always — an older checkpoint simply carries zero in the echo bits.
  (An 8.2 checkpoint that *does* carry echo bits is rejected by 1.0–7.2
  binaries as reserved: compatibility is one-way. See
  [ECHOES.md](ECHOES.md).)
- The ending archive keeps its exact seven-byte record in
  `SFCETA`/`SFCETB`: magic, version 1, sequence, mask bits and the
  little-endian CRC-16/CCITT, with the same two-copy recovery rules.
  Only the valid mask grew: `0x0f` → `0x1f` in 8.2 for the fifth
  ending's bit, then `0x1f` → `0x3f` in 11.2 for DAYBREAK's.
- No journal field is added to `Player`, the checkpoint or the archive,
  and no third archive exists.

The journal simply reads bytes that already exist.

## Tests

`make test` / `make check` (host, GCC with AddressSanitizer and
UndefinedBehaviorSanitizer) ran **34 groups** at Phase 8: all 30 from Phase 7 plus

- **journal route, scene guards, helpers and read-only progress** —
  pause → map → journal → back (both DEL and CLEAR), Map row restored,
  resume targets preserved, byte-for-byte `Player` equality after every
  round trip and after three repeated cycles, the ending archive
  untouched (ready and empty), rejection of injected journal scenes
  from title/dialogue/battle/Engine-test states and of an invalid
  journal cursor, the title clearing the pause chain, all three keeper
  states on every keeper, NULL and invalid-id safety, and all 16 cache
  combinations with and without the invalid extra bits;
- **journal route, columns, derived values, bounds and map return** —
  the map footer's new control, the heading, room, objective, exact
  letter words across all three states, all four chime values, all 16
  cache found/missing layouts, charm unlock and equipped states, live
  pack and HP, all six keeper names and states in wine/gold/mint on
  their one-line rows (name left, word right-aligned to x280),
  **all eight echo-flag combinations with the exact `0/3 … 3/3` count
  and per-fragment found/missing words while the cache total stays
  `4/4`**, column-gutter and panel-boundary probes, the quiet band
  under the echo block, an idle frame that draws nothing, a
  byte-identical map after the round trip, and cold-repaint equality
  for every frame through `compare()`.

**Phase 12:** the suite ran **55 groups** (2,651 cold paints) at 12.2;
every Phase 11 group above is preserved and `shoal_map_journal` adds
the six-row right column with Morrow's row in all three states, the
name/state non-overlap probe and the Echoes block still below.

**Phase 13:** the suite now runs **61 groups** (2,724 cold paints);
every Phase 12 group above is preserved and `resonance_view` adds the
new **Shoal** line in the empty band at y147 — lilac label at x196,
right-aligned gold **Quiet** / mint **Sung** word ending at x280 —
with the `IVORY` band probe at y142–157 still reading zero and no
existing row moved.

GCC's static analyzer is also run at `-O1` and `-O2`, and the native
release/debug builds must pass `tools/verify.py`.

## Not verified

- **Native CEmu execution:** not run — the runner needs a TI-OS ROM,
  none is obtainable from permitted sources, and the CEmu GUI needs Qt
  packages this environment cannot install. `autotest.json` keeps its
  four Phase 5 placeholder CRCs.
- **Physical TI-84 Plus CE:** never tested. No hardware claim is made.
- Screenshots: none. The host GraphX fake is a pixel-regression tool,
  not a calculator.
