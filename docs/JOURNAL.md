# SoulFallCE Field Journal

**Phase 7** adds a read-only **Field Journal** to the pause → map route.
It summarises the live adventure — current room and objective, Pip's
letter, the Bellwood chimes, the four treasure caches, the two charms,
the pack, HP and all five keepers — straight from the twelve-byte
`Player` and the world tables. Nothing about the seven-room world, the
four endings, the ending archive, the checkpoints, the battle system,
the movement or the world map changes.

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
| Caches | `player.caches` ∩ `CACHE_ROOMS` | `0/4` … `4/4`, then one line per cache room — **Beach, Locks, Grotto, Stair** — reading `found` (mint) or `missing` (wine) |
| Shell | `player.letter` | `unlocked` exactly when Fen has the letter (`DELIVERED`), else `locked` |
| Lens | `player.caches` bit `BIT(GROTTO)` | `unlocked` exactly with the Ink Grotto cache, else `locked` |
| Charm | `player.charm` | `None`, `Shell` or `Lens` — the **currently equipped** charm, in gold |
| Pack | `player.stock[BUN]`, `player.stock[TEA]` | live Brine bun and Glow tea counts |
| HP | `player.hp`, `max_hp()` | current and maximum, from the same `max_hp()` the battle HUD uses |

**Right column.** All five keepers, each with its authoritative state
derived from the `cleared` and `spared` bitmasks:

| Player flags | Journal |
| --- | --- |
| not in `cleared` | **Unresolved** (wine) |
| in `cleared`, not in `spared` | **Defeated** (gold) |
| in `spared` | **Spared** (mint) |

A spared keeper is also cleared, so the spared test is applied first.
There is no fourth state and no duplicate copy of any flag.

## Pure helpers

`world.c` exposes two small pure functions used by the journal and its
tests:

```c
enum JournalKeeperState {
    JOURNAL_UNKNOWN, JOURNAL_UNRESOLVED, JOURNAL_DEFEATED, JOURNAL_SPARED
};
uint8_t journal_keeper_state(const Player *player, uint8_t keeper);
uint8_t journal_cache_count(const Player *player);
```

They never modify the game or the player, never allocate, and fail
safely on a NULL player or an out-of-range keeper id. The cache count
is a popcount of `player.caches & CACHE_ROOMS` — bits outside
`CACHE_ROOMS` can never inflate it.

## Why the journal is read-only — and needs no save

Opening, viewing and closing the journal changes **no byte of
`Player`**: not the room, coordinates, HP, inventory, keeper flags,
cache flags, letter, chime progress or charm. It writes no checkpoint,
touches no ending-archive AppVar and creates no new AppVar. The display
is computed from the live `Player` every time the screen is drawn, so
it always shows the current state — never a stale snapshot — and the
closed journal costs nothing: no timers, no redraws, no file I/O, no
per-frame work of any kind.

Because it stores nothing, the journal needs **no separate save
file**. It is a view, like the world map.

## Why the save and archive formats are unchanged

Phase 7 does not touch persistence:

- `sizeof(Player)` stays **12 bytes**, every field offset is unchanged,
  and `SAVE_VERSION` stays **1** — the same `SFCEVA`/`SFCEVB`
  checkpoints written by 1.0 through 6.2 load as always.
- The ending archive keeps its exact seven-byte record in
  `SFCETA`/`SFCETB`: magic, version 1, sequence, four mask bits and the
  little-endian CRC-16/CCITT, with the same two-copy recovery rules.
- No journal field is added to `Player`, the checkpoint or the archive,
  and no third archive exists.

The journal simply reads bytes that already exist.

## Tests

`make test` / `make check` (host, GCC with AddressSanitizer and
UndefinedBehaviorSanitizer) run **30 groups**: all 28 from Phase 6 plus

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
  pack and HP, all five keeper names and states in wine/gold/mint,
  column-gutter and panel-boundary probes, an idle frame that draws
  nothing, a byte-identical map after the round trip, and
  cold-repaint equality for every frame through `compare()`.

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
