# SoulFallCE difficulty: Standard, Gentle and Tempest

Version 9.2 added one optional combat mode to the two the game already
had. Nothing else changed: no new rooms, enemies, encounters, items,
title rows or pause-menu rows, and no new persistent data. Players who
never open Options keep the exact combat they had in 8.2. Phase 10
(Tideglass) preserved every value on this page unchanged — see
[CHARMS.md](CHARMS.md).

## The three modes

| Mode | Incoming power (before charm) | Hit-protection window | Projectile speeds |
|---|---|---|---|
| **Standard** | enemy base power | **30 ticks** (1.00 s) | unchanged (Phase 8 values) |
| **Gentle** | enemy base power **− 1** | **45 ticks** (1.50 s) | unchanged (Phase 8 values) |
| **Tempest** | enemy base power **+ 1** | **20 ticks** (0.67 s) | every non-zero velocity component **+ 1** in its own direction |

The game runs at 30 fixed updates per second, so a tick is
33.333 ms. Base powers are CLACK 3, BRIAR 3, NIB 4, GALE 4 and
VESPER 5; with no charm the three modes therefore deal
(CLACK/BRIAR) 3/2/3, (NIB/GALE) 4/3/4 and (VESPER) 5/4/5 damage.

**Tempest velocity rule.** The modifier lives in the single
`spawn()` path that every pattern uses, so all seven patterns —
BREAKERS, RAINFALL, QUILLS, CROSSWIND, ORBIT, STORM and DUAL —
receive identical treatment: `dx = 3 → 4`, `dx = −3 → −4`,
`dy = 2 → 3`, a zero component stays zero. The arithmetic is
computed in `int` and clamped to the `int8_t` range before it is
stored, so no velocity can wrap; the current patterns peak at ±4.
Shot spawn positions are unchanged, and a shot that leaves the arena
is removed exactly as before.

**Not changed in any mode.** Attack spawn cadence and attack
duration, dodge arena dimensions, player dodge speed, enemy HP,
trust steps, ACT sequences, battle command order, FIGHT timing,
item healing, mercy/retreat/spare/defeat resolution, and every
ending condition. Tempest's extra pressure comes only from faster
shots, the shorter guard window and one extra point of damage.

## Choosing a mode

The title menu is unchanged (New, Continue, Options, Credits, Engine
test, Endings). Options still has exactly three rows — Text, Tide,
Back — and the Tide row is now a three-state selector:

| Press on the Tide row | Effect |
|---|---|
| `2nd`, `ENTER` or `RIGHT` | Standard → Gentle → Tempest → Standard |
| `LEFT` | Standard → Tempest → Gentle → Standard |

The labels read `Tide: standard`, `Tide: gentle` and
`Tide: tempest`, and the row repaints immediately; moving to another
row and back shows the mode that is actually selected. The help band
under the rows reads:

```
Standard: normal. Gentle: easier.
Tempest: faster, shorter guard.
```

Simultaneous keys are resolved deterministically: one press event
performs at most one transition, and a forward key held together
with `LEFT` counts as a single forward step, so opposing keys can
never advance the mode twice. The Text row keeps its old controls
(`2nd`/`ENTER`/`LEFT`/`RIGHT` toggle instant text) and a Tide change
never touches the Text bit or vice versa.

## Settings are transient

The mode lives in the existing `Game.settings` byte —
`INSTANT = 1`, `GENTLE = 2`, `TEMPEST = 4` — with no new `Game`
field, no new global and no save or archive change:

- **Standard** means neither `GENTLE` nor `TEMPEST` is set.
- The selector only ever produces one of the three valid states;
  `GENTLE` and `TEMPEST` are mutually exclusive (if both bits ever
  arrive from corrupt input, Gentle wins and Tempest never stacks).
- `game_init()` restores Standard.
- Starting a **New Game does not** reset the chosen mode; it lasts
  until the program exits, like every other Options setting.
- Nothing in the difficulty system reads or writes `Player`,
  `Player.progress`, `cleared`, `spared`, inventory, HP, checkpoints
  or the ending archive, and no mode writes an ending by itself.

## Shell charm

Shell still subtracts one from the incoming power **after** the mode
adjustment, in all three modes:

| | no charm | Shell |
|---|---|---|
| Standard (CLACK) | 3 | 2 |
| Gentle (CLACK) | 2 | 1 |
| Tempest (CLACK) | 4 | 3 |

Against CLACK or BRIAR with Shell equipped, Gentle reduces the hit
to 0 — that is the pre-existing 8.2 behaviour, unchanged.

## Why Standard and Gentle are the old game

- Standard is the untouched code path: same spawn function with no
  modifier, same `soul_begin()` power arithmetic as 8.2
  (`base − Shell − Gentle`), same 30-tick guard macro.
- Gentle keeps the exact 8.2 −1 power and 45-tick guard; its
  projectile velocities are asserted byte-identical to Standard's
  for every shot of every pattern.
- Every pre-existing test group from Phases 1–8 runs unchanged and
  must still pass; the new groups only add assertions.

## Tests

At the 9.2 release `make check` ran **39 groups** (27 in `build/check`,
12 in `build/check-render`) and **2,519 cold paints** under
AddressSanitizer and UndefinedBehaviorSanitizer, all fatal; the 10.2
suite keeps every one of those groups and adds the Phase 10 charm
groups (45 groups, 2,546 cold paints — [CHARMS.md](CHARMS.md)); the
11.2 suite again keeps every group and adds the Phase 11 Daybreak
groups (49 groups, 2,586 cold paints — [DAYBREAK.md](DAYBREAK.md)); the
12.2 suite again keeps every group and adds the Phase 12 Shoal groups
(55 groups, 2,651 cold paints — [SHOAL.md](SHOAL.md)); the 13.2 suite
again keeps every group and adds the Phase 13 Glass Song groups
(61 groups, 2,724 cold paints — [RESONANCE.md](RESONANCE.md)).
Coverage added in Phase 9:

- **tide selector:** both wrap directions with `2nd`, `ENTER`,
  `RIGHT` and `LEFT`, simultaneous opposing keys (one step, forward
  wins), Text independence, away-and-back preservation, Back's
  cursor behaviour, `game_init()` restoring Standard, New Game
  preserving the mode, no invalid `GENTLE|TEMPEST` state, and
  proof that an Options session touches nothing but the settings
  byte (Player and archive bytes compared before and after).
- **combat modifiers:** power and guard for all three modes with
  and without Shell, exact HP loss per hit, the 30/45/20 windows
  counted tick by tick, `battle_ready()` still failing closed in
  every mode, and velocity equality/offset checks for all seven
  patterns (positive, negative and zero components, spawn origins
  unchanged, nothing outside ±4).
- **all patterns × all modes:** every keeper, trust level and
  attack turn runs a full no-hit dodge under Standard, Gentle and
  Tempest; shot counts stay within `SHOT_LIMIT`, every live shot
  stays inside the arena bounds, and all seven patterns are seen in
  each mode. The deterministic routes for QUILLS and DUAL hold the
  fan gap (~y20 for the first eight ticks) under Tempest because the
  faster lanes reach the centre about eight ticks earlier; the
  Standard and Gentle routes are the original ones, untouched. The
  evidence: all three modes clear every pattern without a hit.
- **full routes:** the complete five-ending script (CHORUS,
  SILENCE, ECHO, WATCH and a real REMEMBRANCE playthrough with all
  three echoes) runs once per mode — fifteen full playthroughs —
  with identical inputs, ending selection and archive writes; the
  mode byte is unchanged by every route.
- **renderer:** all three labels inside the Options panel (text
  column bounds checked), both help lines inside the help rect
  (every MINT pixel proven to lie in `rect(33,172,254,22)`),
  immediate incremental repaints that `compare()` replays
  pixel-identically against cold paints, wrap back to the standard
  frame byte-for-byte, and no idle redraws.

## Verification limits

These are host tests with fake GraphX/FileIOC/keypad layers. They do
not execute the CE rasterizer, TI-OS, the physical keypad or USB,
and no CEmu or physical-calculator run was performed (no TI-OS ROM
is available on permitted hosts). "Fair" here means: every pattern
is provably clearable without a hit at 30 updates/second with
deterministic inputs in all three modes. It is not a claim about
human play on hardware.
