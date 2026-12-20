# SoulFallCE world map and Field Journal

*(Phase 5 introduced the map; Phase 7 added the Field Journal
navigation described in the marked section below; Phase 12 added the
eighth node and the optional landing described in the marked section
below. The Phase 5 measurements are preserved unchanged.)*

**Phase 5** adds a read-only world map to the pause menu: all seven
rooms, their real connections, the live story locks, keeper progress and
the current objective — drawn straight from the authoritative `rooms[]`
data. The seven-room world, collision, transitions, interactions and
saves are untouched, and **the save format is byte-for-byte unchanged**
(12-byte `Player`, `SAVE_VERSION` as in 1.0–4.2).

All numbers below come from the Debian host build and, where marked,
the simulated 48 MHz CEmu core. **No physical calculator and no TI-OS
ROM were used.**

## How to open and close the map

1. While **exploring the field**, press `CLEAR` to open the pause menu.
2. The pause menu now has six rows: **Resume, Map, Items, [charm], Save,
   Go to title**. Move to **Map** and press `2nd`/`ENTER`.
3. The **WORLD MAP** screen opens.
4. Press `DEL` or `CLEAR` to return to the pause menu with **Map**
   still selected; press `2nd` on **Resume** (or `CLEAR`/`DEL` from the
   pause menu) to continue playing.

**Phase 7 addition — the Field Journal.** From step 3 (the map open),
press `2nd`/`ENTER` **on the map** to open the read-only **FIELD
JOURNAL**; press `DEL` or `CLEAR` **in the journal** to return to the
map, then continue at step 4 exactly as before. The map footer now
reads `2nd: journal    DEL or CLEAR: pause` so the extra control is
always advertised; the journal footer reads `DEL or CLEAR: return to
map`. The pause menu is unchanged (still six rows), and the journal is
reachable only through this field-pause → map route — never from the
title, dialogue, battle or Engine-test pauses. See
[JOURNAL.md](JOURNAL.md) for every field the journal shows and why it
is read-only; the map itself, its node table, locks, keeper lights and
objective line are untouched from Phase 5. **Phase 17 addition —** the Lamplow objective reads `Deliver the letter` while Pip's letter is carried (before any other errand), then returns to the Phase 5 wording; no other room's objective changed, and the line still comes from the single `objective()` helper that the map, field footer and journal all share.

The map is available **only** from the field pause menu. Dialogue,
battle and Engine-test pauses keep their old two-row menus, and the map
can never be reached from them. Opening or closing the map changes
nothing: room, coordinates, facing, walk cycle, inventory, charm,
keeper progress and objective are all exactly as you left them, and the
map cannot trigger an interaction.

## The seven locations

Nodes are laid out to mirror the real connections (one static byte pair
per room, asserted against `ROOM_COUNT` at compile time):

| Node | Short label | Position |
|---|---|---|
| Wreck Beach | Beach | far left |
| Salt Locks | Locks | between Beach and Lamplow |
| Lamplow | Lamplow | centre of the horizontal row |
| Bellwood | Bellwood | below Lamplow |
| Ink Grotto | Grotto | right of Lamplow |
| Wind Stair | Stair | above Lamplow |
| Bell Crown | Crown | top, above Wind Stair |
| Glass Shoal | Shoal | *(Phase 12)* east of Crown, inside the panel |

The **full current room name** is printed at the top of the panel at
all times, so the short labels never leave you guessing. The current
room's node is filled gold with an ivory frame plus a second gold rim —
immediately recognisable against the night-blue nodes.

## Connections

Lines are drawn by iterating `rooms[r].exit[dir]` through
`atlas_link()` — there is **no second connection table** that could drift
out of sync with the world:

- **Mint** line = passage open right now.
- **Peach** line = passage exists but is locked by the story.
- **No line** = sealed (non-existent) passage.

Each reciprocal pair is drawn exactly once (the lower room id owns it;
one-way exits would be drawn from their own side). The lock colour is
computed from **both ends** of the passage, so a gate blocks the line no
matter which side you look at.

## Locked passages (accurate to story progress)

The pure helper `world_exit_locked(room, direction, player)` answers for
any room; the gameplay `locked()` function now delegates to it, so the
map and the doors can never disagree:

| Passage | Locked until |
|---|---|
| Salt Locks → east | **Clack** cleared |
| Lamplow → north | **Briar and Nib** both cleared (one is not enough) |
| Wind Stair → north | **Gale** cleared |
| Bell Crown → east *(Phase 12)* | **Vesper** cleared (defeated or spared — either opens it) |

## Keeper progress

Each room that actually has a keeper shows a 3×3 light above its node —
rooms without a keeper (Wreck Beach, Lamplow) show nothing:

| Light | Meaning |
|---|---|
| Wine (dark red) | keeper unresolved |
| Sun (bright gold) | keeper defeated |
| Mint | keeper spared (visibly different from defeated) |

The lights read `game.p.cleared` / `game.p.spared` directly — the same
bytes the battle code uses. There is no duplicate progress store.

## Objective

The live `objective()` string is printed on its own line at the bottom
of the panel — the same function the pause-menu hint uses, so it always
matches your actual next step ("East to the locks", "Meet Clack",
"Climb north", …).

## Phase 12 addition — the eighth node

Glass Shoal is drawn from the same helpers as the original seven:
one byte pair in `atlas_nodes` (210, 70 — east of Crown, inside the
panel), the label `Shoal` centred on its own line clear of `Crown`,
and the `CROWN → SHOAL` line produced by `atlas_link()` over the
reciprocal `rooms[]` exits — no second connection table. The line
follows the shared `world_exit_locked()` gate: **peach while Vesper
stands, mint once the bit is set**, computed from both ends, so the
lock reads correctly from either node. East of the Shoal node nothing
is drawn (that exit is sealed). The warden light above the node obeys
the same wine/sun/mint rule as every other keeper light, and the live
objective line prints the shoal's own `objective()` string when you
are standing there. Eight unique nodes stay inside the panel with all
labels above the bottom rule; the original seven coordinates are
byte-identical to Phase 5.

## Rendering behaviour

- The map is a proper scene (`ATLAS`) in the existing state machine,
  reached only from the field pause menu and returning to it with the
  Map row selected.
- It draws through the Phase 3 renderer: two GraphX pages, per-page
  history, deferred LCD copy. Opening the map is **one cold full-screen
  paint**; while the map is open the engine sees `redraw == STILL`, so
  **zero** CPU is spent on it per frame, and no third graphics buffer
  exists.
- Draw order is background → connections → opaque node boxes → label
  backdrops → labels → keeper lights → objective, so no line ever
  shows through a label and no ghost pixels survive a close/reopen.

## Memory and size

| Item | 4.2 | 5.2 |
|---|---|---|
| Writable static RAM (BSS) | 363 B | 363 B — **the map adds none** (verified: `.bss` still `D052C6`–`D05431`) |
| Release `.text` | 28,164 B | 29,683 B |
| Release `.rodata` | 15,551 B | 15,722 B (+14 B node table, short labels, map strings) |
| Release `.8xp` | 23,808 B | **24,684 B** (+876, still ZX0-compressed) |
| Debug `.8xp` | 45,666 B | 47,356 B |
| `draw_atlas` stack frame | — | 29 B (largest single frame remains `save_write` at 52 B) |

There is no dynamic allocation, no map bitmap, no sprite cache and no
temporary connection array: the map is drawn from ~14 bytes of
coordinates plus the existing room data. The only new writable bytes in
the whole phase are none — `ATLAS` reuses `game` fields that already
existed.

## Tests

`make test` runs **25 host groups** under ASan/UBSan — the original 23
plus (2,239 cold paints matched in the renderer suite):

- `atlas()` — pause→Map→open→close (both `DEL` and `CLEAR`)→resume with
  room/coordinates/facing/progression byte-identical; seven unique
  nodes inside the panel; exactly six connections, each drawn once,
  every one reciprocal, sealed passages never drawn; every locked gate
  before and after its requirements (including one-branch-keeper
  half-states); `world_exit_locked` ≡ `locked()` for all gate/clear
  combinations; keeper lights for none/open/beaten/spared and invalid
  ids; five consecutive open/close cycles without drift.
- `atlas_view()` — real-renderer pixels: gold current node and rim,
  mint/peach connection colours at exact midpoints (open vs gated,
  before **and** after setting `cleared`), keeper light colours, the
  objective line, one-cold-screen budget (`copied == 0`), clean return
  to the pause menu, and cold-replay equality for every frame via
  `compare()`.

**Phase 12 tests.** The suite ran **55 groups** (2,651 cold
paints) at 12.2; the original `atlas()` and `atlas_view()` groups are preserved
unchanged and two groups were added for this section: `shoal_world`
(room data, the shared gate from both sides, keeper/journal/atlas
views and the bounded portrait map) and `shoal_map_journal` (node,
shut/open landing colours, sealed stub, warden light states, label
clearance and objective on the real renderer).

**Phase 13 tests.** The suite now runs **61 groups** (2,724 cold
paints); every group above is preserved and `resonance_view` adds the
Glass Song station frames (dormant, lit, sung), the clue and
requirement dialogs, the HP meter and the journal Quiet/Sung line
([RESONANCE.md](RESONANCE.md)). **Phase 17 tests.** The suite runs **88 groups** (2,916 cold paints) with the eight-room objective matrix and the state-dependent signs pinned; the Phase 5 map assertions above are unchanged.

## Known limitations

- The map shows all eight rooms from the start; there is no fog of war
  or visited-room history (nothing is persisted — saves are unchanged).
- It is read-only: no panning, no fast travel, no map markers beyond
  the current room and keeper lights.
- The scene is static while open; story progress made in another session
  simply appears next time you open it (there is nothing to update).
- CEmu screenshots and any native-level checks depend on the
  environment's emulator tooling; host pixel tests are the authoritative
  visual regression here.
