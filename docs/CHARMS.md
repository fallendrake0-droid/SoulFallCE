# Charms

Version 12.2 of SoulFallCE equips one charm at a time from the pause
menu's fourth row. The first three charms are unchanged from every
earlier release; **Tideglass** is the fourth, added in Phase 10 as the
reward for finding all three memory Echoes. Nothing here changes a
battle rule that already existed: only the numbers in the tables below
are new, and they are exactly the numbers the code applies.

## The four charms

| Charm | Value | FIGHT damage | Incoming damage |
|---|---:|---:|---:|
| No charm | 0 | +0 | +0 |
| Shell | 1 | +0 | −1 |
| Lens | 2 | +2 | +0 |
| Tideglass | 3 | +1 | −1 |

The numeric values are save data: 0, 1 and 2 keep the meaning they have
had since 1.0, and Tideglass is 3. `CHARM_COUNT` is 4; any byte outside
`[0, 4)` is rejected by the save validator and by scene validation, and
no code may index the charm-name array with it.

Exactly one charm is equipped, so the FIGHT bonuses never stack: with
Lens equipped the bonus is +2 and Tideglass's +1 does not apply, and
vice versa. The incoming −1 of Shell and Tideglass is the same single
term in the damage formula, applied after the Tempest +1 and before the
Gentle −1:

```
power = enemy_base + tempest(0/1) − shell_or_tideglass(0/1) − gentle(0/1)
```

For an enemy with base power 3 that gives exactly:

| Difficulty | No charm | Shell | Lens | Tideglass |
|---|---:|---:|---:|---:|
| Standard | 3 | 2 | 3 | 2 |
| Gentle | 2 | 1 | 2 | 1 |
| Tempest | 4 | 3 | 4 | 3 |

Guard windows stay 30 / 45 / 20 ticks for Standard / Gentle /
Tempest, projectile velocities are byte-identical with and without
Tideglass, and no settings bit or `Game` field was added for charms.
Phase 13 gives Tideglass one more role: it is the only charm that can
play the **Glass Song** in Glass Shoal (`charm == TIDEGLASS` is one of
`resonance_ready()`'s four prerequisites), where it trades its +2
song for a permanent +2 maximum HP — the combat bonuses above are
untouched, and switching away mid-song simply resets the sequence
([RESONANCE.md](RESONANCE.md)).

## Unlocking

The single unlock rule is the pure helper
`charm_unlocked(const Player *player, uint8_t charm)`:

| Charm | Unlocked when |
|---|---|
| (null player, or id ≥ 4) | never |
| No charm | always, for a valid player |
| Shell | `player->letter == DELIVERED` |
| Lens | the Grotto cache bit is set in `player->progress` |
| Tideglass | all three memory Echo bits are set in `player->progress` |

Tideglass therefore needs the Keel, Lantern and Dawn fragments together
— it does **not** require any keeper to be spared, and a player who has
spared every keeper but found no Echoes still cannot equip it. The
helper reads the Player only: no save writes, no archive writes, no
`game` globals, no difficulty dependence, no rendering.

## Switching

The pause menu's charm row cycles in a fixed order:

```
No charm → Shell → Lens → Tideglass → No charm
```

Anything the player has not unlocked is skipped, so:

- nothing unlocked → the row stays on *No charm*;
- Shell only → *No charm* ↔ *Shell*;
- Lens unlocked but Shell not → *No charm* ↔ *Lens*;
- Tideglass unlocked with Shell or Lens locked → the cycle still
  reaches Tideglass and skips the missing one;
- everything unlocked → the full four-charm loop.

One press event performs at most one transition (the cycle probes at
most three successors and stops at the first unlocked one), the search
is a bounded loop with no recursion, and a corrupt current value (4 or
any byte ≥ 4) recovers to the first unlocked charm instead of indexing
out of range. Changing charms touches only `Player.charm`: Echoes,
caches, letter, keeper states, HP, inventory and the archive are
byte-identical before and after.

## The pause help line

The hint under the charm row reports only what is true right now:

| State | Hint |
|---|---|
| no non-NONE charm unlocked | `Find a charm to equip it.` |
| at least one charm unlocked, Tideglass still locked | `Echoes make Tideglass. 2nd: switch` |
| Tideglass unlocked | `2nd: switch charm` |

All three fit the 242-pixel hint band (159 / 232 / 117 pixels at the
game font's advances). The equipped label is drawn inside its option
box; the Tideglass label is `Tideglass  +1 atk, -1 dmg` (160 pixels of
the 177 available), because the unabbreviated `Tideglass +1 attack,
-1 damage` would be 204 pixels and would cross the box border.

## Tideglass and the endings

Tideglass does **not** independently unlock REMEMBRANCE. The final-choice
rule reads only `progress` and `spared` (all three Echo bits plus every
keeper spared, or the original four outcomes); no ending rule reads
`Player.charm`. Collecting the three Echoes is what opens the fifth
ending — equipping the charm they reward changes nothing about it.

## Difficulty compatibility

Tideglass applies its +1 FIGHT and −1 incoming in Standard, Gentle and
Tempest alike: the charm term is independent of the difficulty terms.
All twelve charm-and-difficulty combinations are asserted against the
exact table above, every enemy base power stays inside 1..127 after the
modifiers, and the Phase 9 Options selector, settings bits, mode
persistence and Standard/Gentle 8.2 behaviour are untouched (all 39
Phase 9 groups still pass unchanged, apart from one test constant that
moved from `LENS + 1` to `CHARM_COUNT` because 3 became a valid charm).

## Save compatibility (one-way)

- The record is still 18 bytes, `Player` is still 12 bytes, `charm` is
  still byte 11, `SAVE_VERSION` is still 1, and the AppVar names are
  still `SFCEVA` / `SFCEVB`. No migration exists because none is needed.
- Version 12.2 loads every checkpoint written by 1.0 through 11.2
  (charm values 0–3) byte-for-byte unchanged, verified with handcrafted
  old records, not only with files the new binary wrote.
- Version 12.2 can save charm value 3, but only when all three Echo
  bits are present; a record claiming Tideglass without them is
  rejected as damaged on read, and the same rule refuses the write.
- **A 9.2 or older binary rejects a checkpoint containing charm value
  3.** This is a one-way compatibility extension: newer saves with
  Tideglass do not load on older binaries. Older saves always load on
  12.2. There is no downgrade path and no save-version increment.
- The ending archive (`SFCETA` / `SFCETB`, seven bytes, six bits since
  11.2) is never opened or modified by any charm operation.

## Tests

Host tests (AddressSanitizer + UndefinedBehaviorSanitizer) cover:

- `charm_unlocks` — null player, every byte value of the id, Shell and
  Lens conditions, all eight Echo combinations, and proof that keeper
  spare counts never affect Tideglass;
- `charm_cycle` — all seven unlock subsets, wrap direction, one step per
  event, corrupt-value recovery, and byte-identical Player progress
  across eight full wraps;
- `charm_combat` — the real `strike()` and `soul_begin()` results for
  all four charms (FIGHT +0/+2/+1, incoming 3/2/3/2 on base 3);
- `charm_difficulty` — the exact 3×4 power table, guards 30/45/20, all
  five enemies in all twelve combinations inside 1..127, and first
  volleys identical with and without Tideglass in Standard and Tempest;
- `charm_save` — handcrafted 1.0–9.2 records for charms 0–2, a Tideglass
  round trip, rejection of a missing Echo on read and write, rejection
  of ids 4/5/255, the 18-byte record and 12-byte Player pins, and
  archive bytes untouched;
- `charm_view` — the pause label and all three help states against the
  real renderer, the Journal's gold Tideglass name with its neighbouring
  rows intact, no pixel escape from either box and no idle repaints.

Together with the untouched Phase 8/9 groups this is **45 groups and
2,546 cold paints**; the 11.2 suite keeps every one of them and adds
the four Phase 11 Daybreak groups — **49 groups and 2,586 cold
paints** ([DAYBREAK.md](DAYBREAK.md)); the 12.2 suite keeps every one
of them and adds the six Phase 12 Glass Shoal groups — **55 groups and
2,651 cold paints** ([SHOAL.md](SHOAL.md)); the 13.2 suite keeps every
one of them and adds the six Glass Song groups — **61 groups and
2,724 cold paints** ([RESONANCE.md](RESONANCE.md)).

## What has not been verified

Host tests and native build verification are the whole of the evidence:
the game has never run in CEmu or on a physical TI-84 Plus CE in this
work, because no TI-OS ROM is available on the permitted hosts. The
CE rasterizer itself is not executed by the test doubles; renderer
claims rest on the fake framebuffer comparisons. All numbers above come
from the code and the measured build artifacts, not from estimates.
