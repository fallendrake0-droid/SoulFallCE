# TIDELIGHT — the seventh ending

**Version 14.2** adds one optional ending to the six already in the game.
Everything else — rooms, keepers, encounters, charms, difficulty modes, the
12-byte `Player`, the 18-byte record, `SAVE_VERSION` 1 and the AppVar names —
is unchanged. The [archive](ARCHIVE.md) grows from six bits to seven, and the
Endings gallery from six rows to seven.

## The seven endings

| Id | Name | Since | Rule |
|----|------|-------|------|
| 0 | CHORUS | 1.0 | every story keeper spared |
| 1 | ECHO | 1.0 | at least one, not every, story keeper spared |
| 2 | SILENCE | 1.0 | no story keeper spared |
| 3 | NIGHT WATCH | 1.0 | the player stays at the Tide Bell |
| 4 | REMEMBRANCE | 8.2 | all three Echoes found and every story keeper spared |
| 5 | DAYBREAK | 11.2 | the five preconditions of `daybreak_ready()` |
| 6 | TIDELIGHT | 14.2 | all seven conditions of `tidelight_ready()` |

Ids 0–5 keep their exact meanings from every earlier release; TIDELIGHT is
appended as id 6, and `ENDING_COUNT` becomes the exclusive bound **7**
everywhere (gallery rows, archive bits, validation, static asserts).

## Unlock requirements — all seven, at the final choice

`tidelight_ready(const Player *)` in `src/world.c` is a pure predicate: it
reads only the Player, never writes, and a NULL player returns false. It
returns true only when **all seven** hold:

1. every one of the five original story Keepers is spared
   (`(spared & STORY_KEEPERS) == STORY_KEEPERS`);
2. all three memory Echoes are found (`(progress & MEMORY_FLAGS)`);
3. all four caches are opened (`(progress & CACHE_ROOMS)`);
4. the letter was delivered (`letter == DELIVERED`);
5. all three chimes are tuned (`tune == 3`);
6. **Morrow was spared** (`spared & BIT(MORROW)`);
7. **the Glass Song was found** (`progress & SHOAL_RESONANCE`).

Conditions 1–5 are exactly `daybreak_ready()`'s five — that helper is
untouched, so DAYBREAK remains reachable whenever any one of the seven
fails. The two new conditions are the two optional parts Phase 12 and
Phase 13 added: the spare sixth keeper and the Shoal resonance. Neither
may block any older ending; only together do they lift the ring to
TIDELIGHT. The resonance bit **proves** the puzzle was solved, so nothing
here re-runs it.

There is no Tideglass, HP, inventory, difficulty, ordering, room, position
or archive requirement.

## Final-choice priority (exact)

At the Tide Bell (`FINAL` choice, `talk_step()`):

| Player state | Ending |
|---|---|
| Stay selected | **WATCH**, unconditionally — even at full completion |
| all seven conditions | **TIDELIGHT** |
| Daybreak's five (Morrow and/or resonance missing) | **DAYBREAK** |
| all three Echoes + every story keeper spared | REMEMBRANCE |
| every story keeper spared | CHORUS |
| no story keeper spared | SILENCE |
| otherwise | ECHO |

The table rows around DAYBREAK are explicit in the tests: Morrow
unresolved/defeated/spared and resonance missing/complete yield DAYBREAK
except the full seven (TIDELIGHT) and Stay (WATCH).

## Archive format — seven bits, same seven bytes

The record is still **7 bytes**, `FORMAT` 1, `SFCETA`/`SFCETB`, same CRC,
sequence, backup and fail-closed rules. Only `ARCHIVE_VALID_MASK` grows:

- **`0x3f` → `0x7f`**: bit 6 is TIDELIGHT; bit 7 remains rejected
  everywhere (`read_slot` marks any record carrying it damaged, so
  `archive_load()` never returns it);
- `archive_record()` accepts ids 0–6 and rejects `ENDING_COUNT` (7) and
  above without writing, stays idempotent, and only sets the in-memory
  mask after the record has been read back verified;
- old handcrafted fixtures with masks `0x0f`, `0x1f` and `0x3f` load with
  their exact bytes — no migration, one-way extension: a 14.2 archive with
  bit 6 set is **rejected by 13.2 and every earlier binary**, while 14.2
  loads every valid earlier record.

## Gallery and title (layout and controls)

- The title label is built from fixed pieces and reads **`Endings n/7`**
  from the verified mask (`count_bits(mask & 0x7f)`), or `Endings n/a`
  when the archive is damaged or unavailable. The 12-byte buffer holds
  the longest form (`Endings7/7` needs index 10) and terminates at 11.
- The gallery draws **seven rows**: first row at **y54**, pitch **17**
  (row 7 at y156), labels at row y+4, notice band at y178, footer at
  y217. A dedicated `gallery_option()` gives each row a **15-pixel**
  highlight with the gold bar at y+15 — one clear pixel above the next
  row — so the shared `option()` (title and pause menus) is untouched
  and no selection ever overlaps its neighbour.
- Navigation is a linear wrap both ways across all seven rows; locked
  rows stay selectable but read as dim and explain themselves instead
  of opening; archive failures keep their own notices; the archived
  view is read-only and returns to the exact row; leaving returns to
  the title with **Endings** selected; no Player byte or checkpoint is
  ever written by the gallery.

## The ending screen

Text (measured with the real font and `gfx_GetStringWidth()`):

- title `TIDELIGHT`;
- opening line `Five keepers rest; Morrow keeps the shoal.`;
- final line `Every voice belongs to the morning.`;
- caption `Six voices to dawn.`;
- live statistics line `Voices: 6 / 6` (the five Keepers plus Morrow —
  an archived view shows only `From the archive`, never a counter).

Art — GraphX primitives only, no large bitmaps, no sprite-id or data
changes: Morrow's `GLASSBIRD` shore-bird at the centre, three reflective
glass pools with a light on each, six gold voices gathered around, the
sun rising in the glass water and the bell's light beam reaching the
shore. The composition is byte-identical live and archived; an archived
view leaks no inventory, HP, letter, keeper, difficulty or live Player
data, and none of the six older endings ever draws the pools.

## Compatibility

- `sizeof(Player)` stays 12 (progress at offset 8, charm at 11),
  `SAVE_VERSION` 1, 18-byte record, `SFCEVA`/`SFCEVB` unchanged; **no new
  Player field and no new progress bit** — the archive is TIDELIGHT's
  home. 14.2 loads every valid 13.2 checkpoint (bit 7 included) and
  every earlier archive; the downgrade stays one-way.
- TIDELIGHT is independent of every setting: all four charms, all three
  difficulties, `INSTANT`, and the equipped charm are never read.
- No Phase 9–13 combat, movement or puzzle rule changed; `daybreak_ready`
  keeps its exact five requirements.

## Tests (79 groups, 2,854 cold paints)

(Phase 15 grew the suite from 68 to 70 groups — the two audit-fix
regression groups, cold paints unchanged; Phase 16 added the seven
combat check groups and two combat renderer groups, taking the suite
to 79 groups and 2,854 cold paints — see
[PLAYTEST_AUDIT.md](PLAYTEST_AUDIT.md) and [COMBAT.md](COMBAT.md))

All 61 Phase 13 groups are preserved untouched; Phase 14 adds seven:

- **`tidelight_rules`** — the seven conditions one at a time from full,
  NULL, no mutation of the Player, and the Morrow × resonance matrix
  around full DAYBREAK (both helpers and the real choice);
- **`tidelight_route`** — a full run through the real interactions:
  Morrow spared on the Shoal, the three stations sung, every cache
  opened, the bell rung — archive bit 6 set, the Player byte-identical
  across the decision, the mid-route checkpoint still loading, and the
  same run without the spare ringing DAYBREAK;
- **`tidelight_final_choice`** — the real TALK interaction across the
  full priority matrix with all seven ids reachable;
- **`tidelight_combinations`** — 4 charms × 3 difficulties × Morrow ×
  resonance, with `daybreak_ready` asserted unchanged throughout;
- **`tidelight_archive`** — seven ids to `0x7f`, bit 6 recorded,
  idempotency, ids ≥ 7 rejected without writing, bit 7 invalid, handcrafted
  `0x0f`/`0x1f`/`0x3f` fixtures, unchanged bit meanings, wrap, backup,
  ambiguous fail-closed, a failed write setting no bit 6 then retrying,
  checkpoint independence, and the 7-byte `FORMAT` 1 records;
- **`tidelight_gallery`** — `Endings n/7` and `n/a` measured, all seven
  labels, row 6 selection and wrap both ways, highlight geometry, locked
  style, open-and-return to row 6, title Endings selection, notices below
  the rows, and read-only Player;
- **`tidelight_view`** — title and both lines measured, the art in both
  views, both captions, no live-data leakage (byte-identical archived
  paints with a rich live Player), the six older endings' art and text
  intact, the seven-entry tables and static asserts, and incremental
  frames matching cold repaints.

## Budgets (14.2)

| Measure | 13.2 | 14.2 | Budget |
|---|---|---|---|
| Release `.8xp` | 29,142 B | **29,529 B** | ≤ 30,500 B |
| Debug `.8xp` | 56,572 B | **57,699 B** | — |
| Linked image (`.bin`) | 55,293 B | **56,420 B** | — |
| `.text` | 36,302 B | **37,306 B** | — |
| `.rodata` | 18,307 B | **18,430 B** | — |
| `.bss` (writable static) | 381 B | **381 B** | ≤ 400 B |
| Largest stack frame | 52 B | **52 B** | ≤ 52 B |
| Test groups | 61 | **68** | ≥ 61 + 7 |
| Cold paints | 2,724 | **2,778** | reported |

The archive is unchanged in size: the mask byte simply carries one more
meaning.
