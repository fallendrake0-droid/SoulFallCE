# The Three Echoes and the Fifth Ending (Phase 8, version 8.2)

SoulFallCE hides three **memory fragments** in the overworld. Collecting
all three, together with sparing every keeper, unlocks a fifth ending,
**REMEMBRANCE**, alongside the original four. Nothing in the main
objective path changes: a normal playthrough can ignore the echoes
entirely and still reach CHORUS exactly as before.

## Fragment locations

Each room holds exactly one fragment on a dedicated `MEMORY` world
tile — no new rooms, keepers, encounters, title rows, pause rows or
inventory items were added:

| Room | Stamp | Bit | Name in the Journal |
|------|-------|-----|---------------------|
| Wreck Beach | `AT(MEMORY, 5, 6)` | `MEMORY_KEEL` (bit 2) | Keel |
| Lamplow Quay | `AT(MEMORY, 8, 2)` | `MEMORY_LANTERN` (bit 3) | Lantern |
| Ink Grotto | `AT(MEMORY, 4, 2)` | `MEMORY_DAWN` (bit 6) | Dawn |

All three sit on ordinary walkable ground in rooms you already visit
for the letter, the chimes and the chests: the beach is reached from
the start, Lamplow from the beach's east door, and the Ink Grotto from
the quay. The tile is drawn by the existing `feature()` renderer and is
integrated into `nearby()`, `target_name()` (`"Memory"`) and
`interact()`, so it behaves like every other interactable — the footer
prompt reads `2nd: Memory` when you stand near it.

## Discovery: dialogue and visuals

Undiscovered, the fragment is a **gold-framed glyph with a sun star**
on an ink field — a small, deliberate glow that reuses the existing
`star`/`frame` primitives rather than new sprite art. Once collected it
switches to a **night fill with a denim frame and a haze star**: it
dims and never looks like something still waiting to be taken. The
glyph lives at the standard feature origin `(TILE_X + 32, TILE_Y + 40)`
of its stamp.

Pressing `2nd` opens a short, original three-line text (inside the
existing 255-byte `begin_text()` page limit and the standard font):

- **Wreck Beach (Keel):** *"Under the wet sand, a keel. / A ship that
  never sailed home. / Someone sang it down to sleep."*
- **Lamplow Quay (Lantern):** *"The harbor lamp remembers / the night
  it burned for a boat / that never came back."*
- **Ink Grotto (Dawn):** *"Ink pools hold the morning. / The dawn you
  never saw / is still down here, waiting."*

The first interaction grants that room's bit in `Player.progress`
exactly once. Interacting again answers *"The echo is part of you
now."* and grants nothing new. Any collection order works; the three
grants are independent of the four treasure caches (which keep their
own bits and their own `0/4` count — echoes never inflate the cache
total). `objective()` is untouched: the fragments are optional.

## Save layout and compatibility

The `Player` struct is unchanged at **12 bytes**, `SAVE_VERSION` stays
**1**, and the byte at **offset 8** keeps its original name at the
source level: `caches` was renamed to **`progress`**. Its bits are:

| Bit | Meaning |
|-----|---------|
| 0, 1, 4, 5 | treasure caches (Beach, Locks, Grotto, Stair) — `CACHE_ROOMS` |
| 2 | `MEMORY_KEEL` |
| 3 | `MEMORY_LANTERN` |
| 6 | `MEMORY_DAWN` |
| 7 | reserved — never set, never accepted |

`MEMORY_FLAGS` is bits 2|3|6; `PROGRESS_FLAGS` is every valid bit
0..6. The checkpoint record (18 bytes, format 1, CRC-16/CCITT,
alternating `SFCEVA`/`SFCEB` writes) is byte-identical in shape to
1.0–7.2, and `valid()` accepts exactly `CACHE_ROOMS | MEMORY_FLAGS`:

- **Old checkpoints (1.0–7.2) load unchanged** — they simply carry
  zero in the three memory bits, and their cache bits still validate.
- **New checkpoints round-trip** all three memory bits and load on
  8.2 in full.
- **Downgrade limitation (honest):** a 7.2 binary validating an 8.2
  checkpoint that carries any echo bit sees reserved bits and rejects
  the record as invalid. Compatibility is one-way (7.2 → 8.2), never
  bidirectional; do not hand an echo-bearing save to an older binary.
- No new AppVar was added. `journal_memory_count()` is a pure,
  NULL-safe helper; the Journal derives everything from
  `Player.progress` live.

## The Journal echo section

The Field Journal (route unchanged: `CLEAR` → **Map** → `2nd` opens
the World Map → `2nd` opens the **Field Journal**) gains a compact
block under the keeper column: **`Echoes 0/3 … 3/3`** in LILAC with an
IVORY count, then one line per fragment — `Keel`, `Lantern`, `Dawn` —
each showing `found` (mint) or `missing` (wine). The longest name
(`Lantern`) puts its status on the indented line beneath it so
`missing` still fits inside the panel. It is a live, read-only view of
the same byte the save holds: no second copy, no checkpoint, no
Player/archive writes, no idle per-frame work, and it never overlaps
the keepers, the borders, the footer or the quiet band under the last
line.

## The fifth ending: REMEMBRANCE (id 4)

The Tide Bell's final choice decides the ending with this exact
priority (in `talk_step`, `FINAL` case):

1. **Stay** → `WATCH`, always (unchanged).
2. Else, if all five preconditions of the secret sixth ending hold
   (11.2, see [DAYBREAK.md](DAYBREAK.md)) → **`DAYBREAK`** (id 5).
3. Else, if `(progress & MEMORY_FLAGS) == MEMORY_FLAGS` **and**
   `spared == ALL_KEEPERS` → **`REMEMBRANCE`** (id 4).
4. Else if `spared == ALL_KEEPERS` → `CHORUS`.
5. Else if `!spared` → `SILENCE`.
6. Else → `ECHO`.

So the original four remain fully obtainable: a peaceful run that
never touches a fragment still ends in CHORUS, and every other
original condition is untouched. REMEMBRANCE also stays reachable
after 11.2: missing any single DAYBREAK precondition (one cache, the
letter, one chime, one echo or one unspared keeper) falls through to
step 3. REMEMBRANCE's screen is original
writing (no borrowed lyrics) with a distinct composition — the Tide
Bell lit between three echo stars and the caption *Three echoes* — in
the existing night-sky style. The live view shows the run's voice
statistics (`Voices: n / 5`) and, if the archive write failed, the
honest `Archive save failed - DEL: retry` band; the archived view is
strictly neutral: `From the archive`, no live letter, inventory,
keeper statistics or failure band, and a footer that returns to the
gallery instead of the title. There is no new dialogue option.

## The archive's fifth bit

The ending archive (`SFCETA`/`SFCETB`, 7-byte record, format 1, CRC,
sequence, recovery and fail-closed rules — all unchanged) grows only
its valid mask:

- `ARCHIVE_VALID_MASK` **`0x0f` → `0x1f`**: bit 0 CHORUS, 1 ECHO,
  2 SILENCE, 3 WATCH, **4 REMEMBRANCE**; bits 5–7 were invalid until
  11.2 grew the mask again to `0x3f` for `DAYBREAK` = bit 5 (see
  [DAYBREAK.md](DAYBREAK.md) and [ARCHIVE.md](ARCHIVE.md)).
- Old four-ending records (mask ≤ `0x0f`) load without migration, as
  do five-ending records from 8.2–10.2 (mask `0x1f`).
- `archive_record()` accepted ids 0–4 and rejected id ≥ 5 **without
  writing anything** (since 11.2: ids 0–5, reject ≥ 6); a failed
  REMEMBRANCE or DAYBREAK write sets no bit, so the ending screen can
  offer `DEL` to retry without ever falsely claiming success.
- No new AppVar, no record-size change (still 7 bytes).

## Navigation in a normal playthrough

1. Leave the beach north-east as usual; on Wreck Beach walk to the
   gold-framed glyph (south-east of the spawn, past the driftwood) and
   press `2nd` — **Keel**.
2. Cross to Lamplow Quay; the glyph stands between the houses and the
   north fountain — **Lantern**.
3. From the quay, enter the Ink Grotto; the glyph is past the
   crystal shelf — **Dawn**.
4. Spare all five story keepers and ring the Tide Bell: with all three
   echoes held, the *Ring bell* choice plays **REMEMBRANCE**; *Stay*
   still watches, and any missing echo (or a non-peaceful route)
   resolves exactly as in 7.2.

Nothing blocks progress in either direction: the tiles are walkable
around, the texts are short, and the endings gallery shows
`Endings n/6` (or `n/a` when the archive is unusable) since 11.2,
with **REMEMBRANCE** as its fifth row and **DAYBREAK** as its sixth,
each opening only once its bit is archived.

## Tests and verification limits

Phase 8 extended the host suite additively; every Phase 1–7 group is
preserved. At the 8.2 release `make check` ran **34 groups** (23 in
`build/check`, 11 in `build/check-render`) and **2,505 cold paints**
under AddressSanitizer and UndefinedBehaviorSanitizer, all fatal
(9.2 adds the difficulty groups in [DIFFICULTY.md](DIFFICULTY.md)).
Phase 8's new coverage included:

- **world:** each fragment collectible exactly once, all six
  collection orders, all eight flag combinations, room→bit mapping,
  re-interaction, invalid room/helper inputs, cache counts immune to
  echo bits, and reachability without obstruction;
- **save:** `sizeof(Player) == 12` with `progress` pinned at offset 8,
  handcrafted 7.2 records loading unchanged, all eight echo
  combinations round-tripping, bit 7 rejected on read and write, and
  the AppVar names/record shape unchanged;
- **ending:** the full decision table for both choices × eight
  memory combinations × keeper states, plus real playthroughs —
  including a five-keeper REMEMBRANCE route — proving the original
  four endings are still reachable;
- **archive:** five ids written and read, bit 4 accepted, old four-bit
  records valid, bits 5–7 rejected, id ≥ 5 never writes, and a failed
  REMEMBRANCE write that retries and never falsely succeeds, with all
  Phase 6 fault-injection, recovery and sequence tests still green;
- **renderer:** undiscovered vs collected glyph pixels, the Journal's
  exact echo values across all eight combinations, `Endings n/5`, five
  gallery rows with wrap, selection, lock and return-to-row behaviour,
  live ≠ archived REMEMBRANCE where appropriate, the original four
  endings pixel-correct, bounds, `compare()` cold-vs-incremental
  equality and no ghost pixels.

Verification limits are unchanged: these are host tests with fake
GraphX/FileIOC/keypad layers. They do **not** execute the CE
rasterizer, TI-OS, the physical keypad or USB, and no CEmu or
physical-calculator run was performed (no TI-OS ROM is available on
permitted hosts). Native sizes measured from the 8.2
`bin/SOULFALLCE.8xp` build: release **27,431 B**, debug **53,039 B**,
writable static data **380 B** (`.bss` `0x17C`), largest stack frame
**52 B** (`save_write`).
