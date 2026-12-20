# Glass Shoal and Morrow — the optional eighth room

**Version 12.2** adds **Glass Shoal**, a quiet room beyond Bell Crown,
and **Morrow**, its optional warden — the sixth keeper. Both are
strictly optional: the main route, the Tide Bell, the six older
endings and every Phase 11 Daybreak condition are exactly as they
were — only the seventh ending (Phase 14's **TIDELIGHT**, see
[TIDELIGHT.md](TIDELIGHT.md)) ever asks for Morrow. Nothing existing
was renumbered, retextured or re-balanced; the new content is
appended around it.

## The world addition

- **One connection, one table.** `CROWN ↔ SHOAL` lives only in the
  authoritative `rooms[]` rows (`Bell Crown` exit-east → `SHOAL`,
  `Glass Shoal` exit-west → `CROWN`). There is no second connection
  table, and `atlas_link()` draws the passage from the same data as
  every other line.
- **Ids are preserved.** `enum RoomId` keeps `BEACH … CROWN = 0..6`
  with their 1.0 meanings; `SHOAL` is appended as **7**, `ROOM_COUNT`
  becomes 8, `SEALED` stays 255. The original seven map node
  coordinates are untouched.
- **The shared gate.** The Crown's east landing is locked until
  `game.p.cleared & BIT(VESPER)` — defeated **or** spared, either sets
  the bit — through the same `world_exit_locked()` helper every other
  gate uses, so the map line, the pause hint and the door can never
  disagree. The line is drawn **shut (peach) from both ends** while
  Vesper stands and **open (mint)** afterwards; once inside the shoal,
  the west walk-out is always free (you could only have arrived through
  an open landing, and the save validator enforces the same rule).
- **Objective.** In the shoal, `objective()` reads **"Meet Morrow"**
  until the warden is resolved, then **"West to Bell Crown"**. The
  Crown's own objective ("Face Vesper" / "Touch the Bell") is
  untouched; the optional objective never replaces a main-story one.

## Morrow, the glass-pool warden

Morrow fights through the **existing battle system only** — the same
ACT / FIGHT / ITEM / MERCY command row, strike, response, dodge and
resolve paths as every other keeper:

| | |
|---|---|
| HP / power / steps | 44 / 5 / 3 |
| ACT options | **Trace pool**, **Share light** |
| Correct rows (order `0b010`) | Trace → Share light → Trace |
| Dodge patterns | the existing `STORM`, `QUILLS`, `STORM` |
| Retreat | allowed (Morrow is not Vesper) — leaves with no bit set |

- **Wrong ACT** answers with the existing `wrong` line and `COUNTER`
  outcome: no trust lost, nothing recorded — a player can always
  recover.
- **Peace** needs all three trust squares, then **MERCY → Stay**:
  `resolve()` records `cleared` **and** `spared` for Morrow exactly as
  for the other five. **Defeat** (FIGHT to zero) records `cleared` only.
  **Retreat** and a premature mercy record nothing. The encounter
  cannot be farmed: once `cleared` holds Morrow's bit, `room_at()`
  reports the room as sealed and re-interacting does nothing. No
  charm, no Echo, no archive bit and no extra reward comes from Morrow
  — the reward is the one `cleared` bit.
- **Original, restrained dialogue.** Morrow's lines ("Two glass pools.
  One shore.", the hints, replies, wrong/peace/defeat/retreat texts)
  are original Phase 12 writing in the existing slots of the `Enemy`
  struct — the struct itself is unchanged.
- **`enum Keeper` += MORROW.** The five original ids and meanings
  (`CLACK … VESPER = 0..4`) are preserved; `MORROW = 5` is appended
  before `KEEPERS`, which remains the "no keeper" sentinel used by
  keeper-less rooms.

## The two masks and the endings

```c
#define STORY_KEEPERS (BIT(VESPER + 1) - 1)  /* 0x1f — bits 0..4 */
#define ALL_KEEPERS   (BIT(KEEPERS) - 1)     /* 0x3f — bits 0..5 */
```

- **Every ending rule reads story bits only.** The final-choice
  decision (Stay → `WATCH`, then `DAYBREAK`, `REMEMBRANCE`, `CHORUS`,
  `SILENCE`, `ECHO` — the Phase 11 priority, unchanged) evaluates
  `spared & STORY_KEEPERS`. Morrow's bit can be present or absent
  without ever moving the decision; the exhaustive
  `story_ending_compat` matrix rings all 32 story subsets with and
  without Morrow's bit and requires identical outcomes.
- **`daybreak_ready()` is untouched.** It keeps exactly the five
  Phase 11 conditions (all five story keepers spared, three Echoes,
  four caches, letter delivered, three chimes), ignores Morrow
  entirely and stays NULL-safe and pure. A run that spares Morrow but
  misses any Phase 11 condition still gets no Daybreak; a full Daybreak
  run that also defeats or spares Morrow still gets one.
- **No charm, no save field, no new AppVar, no checkpoint change,
  no difficulty or battle-engine change, no menu change.** The
  archive has no Morrow bit: sparing Morrow never writes a keeper
  flag anywhere. Since Phase 14 the archive records endings only and
  holds seven bits (`ARCHIVE_VALID_MASK` `0x7f`, bit 6 = TIDELIGHT);
  `ENDING_COUNT` is 7, and TIDELIGHT — not any save field — is where
  "Morrow was kept" matters.

## Save compatibility (one-way, proven)

The record stays **18 bytes**, `Player` stays **12 bytes** (bytes
0/6/7/8/11 untouched), `SAVE_VERSION`/format stay **1**, and the
AppVars stay `SFCEVA`/`SFCEVB`. The validator gains three gates:

1. `room == SHOAL` requires `cleared & BIT(VESPER)`;
2. `cleared` or `spared` carrying `BIT(MORROW)` requires
   `cleared & BIT(VESPER)` (and the existing *spared implies cleared*
   rule still applies);
3. keeper bits 6–7 stay invalid; everything else is byte-identical.

**One-way only:** every record layout a 11.2 binary accepted — rooms
0–6 and the sealed sentinel in a fully 11.2-legal state — validates
and round-trips unchanged under 12.2 (`shoal_save` proves each room
with handcrafted-era payloads). A 12.2 shoal record is exactly what
old bounds reject (`room 7 >= ROOM_COUNT`, bit 5 outside the old
`ALL_KEEPERS`); no downgrade claim is made in the other direction, and
no version byte changed.

## World map and Field Journal

- **Eight nodes**, original coordinates unchanged; Glass Shoal sits
  **east of Bell Crown** inside the panel (210, 70), labels clear of
  each other, node boxes and light geometry per the existing rules.
  Locked → open line colours and the optional keeper's light
  (wine / sun / mint) follow the same helpers as the other rooms.
- **The journal keeps six one-line keeper rows** in the right column:
  name on the left of the column, the state word right-aligned to the
  panel edge on the same line (`Open` / `Down` / `Free`, all four
  glyphs wide at this font), rows at y78…145, with the Echoes block
  still at y158 and every other field where it was. All three states
  are readable for all six keepers.

## Field rendering

Glass Shoal is an ordinary field room in the existing renderer: its
own theme (pale floor, deep edge, lilac seams, sun glints), scenery
built from the existing primitives (framed water, rocks, crystal
patches), the board sign, the west/locked-east doors with the shared
lock colours, the footer objective and the **six-light HUD row**
including Morrow's dot — clear of the health meter. The warden
portrait is a **new 16×16 sprite appended to the end of the art
enum**: every existing art id and sprite hash is preserved
(`_Static_assert`s updated), and `keeper_sprite()` maps the six ids
through one bounded table (invalid ids fall back to the neutral
stone). Frames stay byte-identical cold and incremental across
enter, leave, save-load state and re-enter.

## The Glass Song (Phase 13)

Version 13.2 adds one optional puzzle inside this room: three glass
stations — **Keel Pool** at tile (3,3), **Lantern Pool** at (7,5) and
**Dawn Shore** at (13,3) — sung in that order while **Tideglass** is
worn and all three memory Echoes are carried. The sequence lives in
the transient `Game.shoal_step` (never saved); wrong stations
scatter back to Keel, missing prerequisites name themselves and change
nothing, and leaving the room resets the song. Completing it sets the
previously reserved progress **bit 7** (`SHOAL_RESONANCE`) once and
restores **+2 maximum HP** through the existing keeper ladder —
permanent, once-only, non-farmable and independent of Morrow. The sign
carries the clue, the Field Journal gains one **Shoal: Quiet/Sung**
line, and every ending, the five DAYBREAK conditions, the 18-byte
record and the archive (six bits after Phase 13, seven since Phase 14)
are untouched by the song. Full details, including
the one-way save compatibility, are in [RESONANCE.md](RESONANCE.md).

## Tests (79 groups, 2,854 cold paints)

(Phase 15 grew the suite from 68 to 70 groups — the two audit-fix
regression groups, cold paints unchanged; Phase 16 added the seven
combat check groups and two combat renderer groups, taking the suite
to 79 groups and 2,854 cold paints — see
[PLAYTEST_AUDIT.md](PLAYTEST_AUDIT.md) and [COMBAT.md](COMBAT.md))

All 49 Phase 11 groups are preserved; six groups were added (the
suite later grew to 55 with Phase 13, 61 with the Glass Song groups
and 68 with the Phase 14 Tidelight groups — see [RESONANCE.md](RESONANCE.md)
and [TIDELIGHT.md](TIDELIGHT.md)):

- **`shoal_world`** — the eighth room entry, the reciprocal landing in
  `rooms[]` alone, the shared Vesper gate from both sides and for both
  outcomes, keeper/journal/atlas views for all three states with
  NULL/invalid safety, the bounded portrait mapping and the shoal
  objective.
- **`morrow_battle`** — stats and bounds (`battle_ready` rejects
  `KEEPERS`), the three deterministic patterns and the shared turn
  counter, a wrong ACT costing no trust and recording nothing,
  premature mercy, retreat through the second mercy row, the defeat
  route and the peaceful route through the real field interaction,
  with no reward beyond the one bit and no archive movement.
- **`shoal_save`** — the unchanged 18-byte/format-1 fixture bytes, the
  full six-keeper shoal round-trip, both new gates defeated and spared,
  *spared implies cleared*, room 7 and bit-6/7 rejection, and every
  11.2-legal room (0–6) round-tripping under 12.2.
- **`story_ending_compat`** — both masks pinned, the exhaustive
  32-subset × Morrow-bit final-choice matrix, Daybreak's five
  conditions with and without Morrow, and the six-bit archive bound.
- **`shoal_map_journal`** — the eighth node, shut and open landing
  colours, sealed stub, warden light states, label clearance, live
  objective, Morrow's journal row in all three states and the Echoes
  block below, all on the real renderer.
- **`shoal_view`** — the field theme, water and surf, board, warden
  portrait pixels, header/footer text, the six-light HUD dot and its
  gap, idle-no-redraw, walking out west and back through the landing
  with the door shown shut and open, and byte-identical cold frames
  across the whole sequence (plus the `{SHOAL, BOARD}` dialogue scene
  in the existing eight-room dialogue group).

## Limitations

- The host suite runs the real game logic and renderer against
  deterministic fakes; it does not execute the CE rasterizer, the
  physical keypad, TI-OS or USB.
- **Glass Shoal and Morrow have not been run on a physical calculator
  or under CEmu in this environment** (no TI-OS ROM is available from
  permitted sources) — behaviour is proven by the host suites only.
- The shoal is optional by design: no ending, no Daybreak condition
  and no main-route requirement reads it.
