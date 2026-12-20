# Phase 16 — Combat Improvement, Encounter Variety and Battle Polish

**Version 15.3.** This report records the Phase 16 combat audit, the
improvements that were implemented and shipped, the balance tables
that now govern every encounter, the deterministic survivability
methodology, and the test and measurement results. No room, keeper,
ending, item, charm, difficulty, save field or story rule was added
or changed; every improvement lives inside the existing battle
system.

## 1. Audit scope and methodology

Every figure below was read from the running source
(`src/battle.c`, `src/soul.c`, `src/arena.c`, `src/enemies.c`,
`src/game.c`, `src/ui.c`) and reproduced through the executable host
harness — never from documentation alone. The audit covered:

- all six Keeper encounters (CLACK, BRIAR, NIB, GALE, VESPER,
  MORROW) end to end: entry, every ACT, FIGHT, ITEM, MERCY, defeat,
  death, retry, retreat and re-entry;
- all seven attack patterns (BREAKERS, RAINFALL, QUILLS, CROSSWIND,
  ORBIT, STORM, DUAL) tick by tick: spawn sites, cadence, velocities,
  collision arithmetic, removal and compaction, attack length;
- the three difficulty modes and four charms in combination, the
  guard windows, the damage formulae and every arithmetic boundary;
- the four battle commands and their feedback, the pause/resume and
  redraw paths, and the fail-closed validation of every scene-owned
  byte (`battle_ready`).

### Audit findings

| # | Finding | Class | Action |
|---|---|---|---|
| A1 | A shot could spawn inside the soul's 10×10 collision box (wall at the spawn edge, rain under a column, a fan arriving from the side, the orbit rail) — zero reaction time, an unavoidable first-tick hit for a player standing in that spot. Reproduced by parking the soul on each pattern's spawn site. | Defect (fairness) | **Fixed** in `spawn()` — see §2 |
| A2 | Each encounter replayed the same three-attack order every lap and on every retry; the sequence never responded to what the player was doing. | Weakness (variety) | **Improved** — see §3 |
| A3 | The strike stripe's mint zone was 1 px short on the left and 3 px wide of the perfect window on the right: two marker frames (cursor 71 and 89) looked perfect and were not, and the extreme perfect frame (72) started one pixel into orange. | Defect (readability) | **Fixed** in `draw_strike()` — see §4 |
| A4 | Collision box, guard arithmetic, shot compaction, bounds, spawn windows, ACT hints, item refusals, mercy preselect, pause/resume and fail-closed resume validation | Audited, correct | No change (§9) |

Nothing else in the combat stack produced a reproducible defect.
Pattern density, attack lengths and damage curves were measured
(§5–§7) and are intentional; they were not altered for the sake of
change.

## 2. Fix A1 — spawn fairness

`soul.c` → `spawn()` now refuses to place a shot inside the soul's
collision box at the moment of spawning. The shot is pushed out
along **x**, ahead of its own travel direction (idle shots move
right), which clears the box by 11 px and, for every spawn site in
the seven pattern tables, stays inside the arena and outside the box
for the rest of its life. The push costs no state, no tables and no
per-frame work: it runs once per spawned shot, only when the box is
actually violated, and never fires for a soul away from the spawn
site — so all previously recorded no-hit routes are untouched.

*Repro (pre-fix):* park the soul at (4,8) under BREAKERS, (84,4)
under RAINFALL, (4,44) under QUILLS or DUAL, (24,44) under ORBIT;
at tick 12 the volley spawns on top of the soul and the first
collision pass takes 3 HP with no reaction time.

*Regression test:* `spawn_fairness` (§10) — seven parks × three
difficulty modes; fails on pre-fix code (`game.p.hp == 20`
assertion), passes after.

## 3. Improvement A2 — trust-rotated attack sequencing

`soul.c` → `soul_begin()` selects
`attacks[id][(turn + trust) % ATTACK_CYCLE]` instead of
`attacks[id][turn]`. The published three-attack table per keeper is
unchanged and still plays in order at trust 0 — every existing route
and configuration test holds — but **each ACT phase-shifts the
cycle**, so as trust grows the barrage reshuffles instead of
repeating the same lap. The index is bounded by construction
(`turn < 3`, `trust ≤ 3`), wraps inside `ATTACK_CYCLE`, and every
derived state still passes `battle_ready`, so a resume mid-attack
remains fail-closed. No new state, bytes or save fields.

## 4. Fix A3 — exact strike stripe

`arena.c` → `draw_strike()` band edges moved from
`{151,…},{170,…}` to `{152,…},{169,…}`. The marker centre is
`cursor + 80`, so the perfect window (cursor 72..88) is exactly the
17 pixel columns 152..168 — which is now precisely the mint+sea zone
— and the outer gradient mirrors about the stripe's centre again
(19/19 px orange, 19/19 px red, 34/34 px wine). Zero code bytes
(two constants). *Regression test:* `strike_alignment` (§10), fails
pre-fix at `lcd[140][151] == ORANGE`.

## 5. The seven attack patterns (measured)

Arena 168×88, soul box 11×11 (±5), shots removed outside
[3, limit−3], `SHOT_LIMIT` 24. Spawn window: tick ≥ 12 and
`tick + 28 < limit` (every shot gets ≥ 28 ticks of life). Cadence is
`beat & mask`, `beat = tick − 12`.

| Pattern | Geometry | Velocity | Cadence (mask) | Notes |
|---|---|---|---|---|
| BREAKERS | 7-lane wall from the left; 3-lane gap rotating {1,4,0,3} | dx +3 | every 32 ticks | The teaching pattern: always ≥ 2 open lanes |
| RAINFALL | columns from the top, x = 14/28 + 28k | dy +2 | every 16 ticks | Column phase alternates per volley |
| QUILLS | 5-way fan from one side, y = 44, dy −2..2 | dx ±3 | every 32 ticks | Side alternates per volley |
| CROSSWIND | 2-lane wall, side alternates per volley | dx ±3 | every 32 ticks | Directional, readable, 5 open lanes |
| ORBIT | 8 shots converging on the centre (3 top, 3 bottom, 2 horizontal rails) | dy ±2, dx ∓2i, rails ±3 | every 32 ticks | Converges on the spawn point — the route leaves early |
| STORM | wall and rain alternating per volley, 2-lane gap | ±3 / +2 | every 16 ticks | Late-game mixed pressure |
| DUAL | twin fans from both sides, 10 shots | dx ±3, dy −2..2 | every 32 ticks | Crossing lanes; UP-first route holds |

Attack length: 132 ticks (4.4 s) for CLACK/BRIAR/NIB, 164 ticks
(5.5 s) for GALE/VESPER/MORROW, **minus 12 ticks per trust step** —
earning trust shortens the fight by up to 36 ticks (1.2 s). Tempest
adds +1 to every non-zero velocity component (clamped, never
wrapped); Gentle's velocities are byte-identical to Standard.

## 6. Difficulty and charm balance (all 12 combinations)

Incoming damage per hit =
`base + Tempest(0/1) − charm_mit(0/1) − Gentle(0/1)`, where
`charm_mit` is 1 for SHELL **or** TIDEGLASS (mutually exclusive
charms; LENS and NONE never mitigate). GENTLE and TEMPEST never
coexist. Guard i-frames after a hit: **30 / 45 / 20** ticks
(Standard / Gentle / Tempest).

| Keeper (base) | Standard | Gentle | Tempest | +Shell/TG Std | +Shell/TG Gent | +Shell/TG Temp |
|---|---|---|---|---|---|---|
| CLACK, BRIAR, NIB (3) | 3 | 2 | 4 | 2 | 1 | 3 |
| GALE (4) | 4 | 3 | 5 | 3 | 2 | 4 |
| VESPER, MORROW (5) | 5 | 4 | 6 | 4 | 3 | 5 |

Minimum possible incoming damage is 1; maximum is 6 (Vesper,
Tempest, no charm). No combination wraps, stacks or reaches 0.
Lens never changes incoming damage; Tideglass mirrors Shell exactly
here and adds +1 to FIGHT. Charm and mode never change velocities,
attack lengths, spawn windows or ACT logic.

**HP and items.** Start 20 HP, +2 per cleared keeper, +2 for the
Glass Song (max 34). Bread heals 9, tea heals 18 (both capped by
`heal()`), clearing a keeper heals 6, FALLEN-retry restores full HP
and the stock captured at encounter entry — a retreat or re-entry
re-captures the *current* stock, so spending is never duplicated.

## 7. FIGHT, ACT, ITEM and MERCY (measured)

**FIGHT.** The marker crosses 160 px in 41 frames (4 px/frame,
≈1.37 s). `d = |cursor − 80|`; perfect `d ≤ 8` (cursor
{72,76,80,84,88}, the whole mint stripe) deals **13**; otherwise
`3 + ((80 − d) >> 3)` → 11 at d 9–16, down to 3 at the edges.
LENS adds +2, TIDEGLASS +1 (never both). Damage clamps at the
keeper's remaining HP; a hit always breaks trust (documented
behaviour); letting the marker run off the bar deals 0 and reads
`The light goes wide!`. Pause during the swing resumes on the same
frame (`battle_ready` pins cursor to multiples of 4 ≤ 160).

**ACT.** The correct next row is the keeper's `order` bit (low bit
first); a wrong guess never moves trust, plays the keeper's own
rebuke and sends the counter attack. Hints (`hint[trust]`) show on
the ACT panel before choosing; MERCY repeats them. Full trust
preselects the MERCY button and switches the panel to mint
`Ready for MERCY`; opening ACT when ready answers
`They trust you. Offer MERCY.` Every keeper's sequence is preserved
exactly (CLACK Count→Return shell, BRIAR Bow→Untangle, NIB
Pose→Add sun, GALE Fold→Salute→Salute, VESPER Listen→Sing→Sing,
MORROW Trace→Share→Trace).

**ITEM.** Two rows only (bounds-checked by `last_row`); refused at
full HP and when empty with distinct messages; a successful use
consumes exactly one and counters into the dodge.

**MERCY.** Spare before trust answers with the hint and changes
nothing; Spare at full trust clears + spares + heals 6. Retreat
leaves cleared/spared untouched and re-entry starts a fresh
encounter; VESPER's row 1 is `Back` and returns to the command menu —
the tower does not let you walk out.

## 8. Deterministic survivability methodology

Every pattern has a fixed arrow-hold route (`dodge_key` in
`tests/test_game.c`) driven through the **real** input path
(`step()`) for the full attack — not a few sampled ticks, not a
field-assignment shortcut:

- `patterns()` — every pattern at every trust level for every
  keeper, HP unchanged, shot bounds and `SHOT_LIMIT` checked every
  tick;
- `patterns_by_mode` — the same full routes in Standard, Gentle and
  Tempest, plus per-mode velocity and spawn-coordinate proofs;
- `spawn_fairness` — parked-soul spawn sites in all three modes
  (A1);
- `attack_timeline` — exact limits with trust discounts, exact
  volley ticks per spawn mask, growth only at volleys, clean ends;
- `difficulty_routes` / `play()` — six complete story routes per
  mode through the real encounter flow.

A no-hit result is claimed only where these tests assert HP
unchanged across the whole attack.

## 9. Audited — correct, unchanged

- Collision arithmetic (`(unsigned)(dx+5) ≤ 10`), guard decrement
  and re-hit timing, dense-prefix compaction (replacement never
  precedes the cursor, `count` never exceeds 24), out-of-bounds
  removal, Tempest clamping.
- `battle_ready` fail-closed validation of id, turn, command, HP,
  trust, outcomes, strike cursor, pattern, limit parity, shot count,
  soul bounds and the resume-time shot-prefix scan.
- Attack table contents (adjacent repeats such as CLACK's double
  wall are deliberate gap-variation, and now reshuffle under §3).
- Portrait/stats reuse across battle panels, guard frame colour,
  HP meter incremental repair, pattern name/time bar labels, footer
  instructions, FALLEN retry options.

## 10. Test coverage (Phase 16)

All 70 Phase 15 groups and every assertion are preserved. Nine new
groups were added (each shown to fail on pre-fix code where it pins a
defect):

| New group | File | Covers |
|---|---|---|
| `spawn_fairness` | test_game.c | A1: seven spawn-site parks × three modes, first volley cannot touch a parked soul |
| `trust_rotation` | test_game.c | A2: published tables at trust 0, phase shift per trust, turn wrap, resume-safe |
| `keeper_acts` | test_game.c | All six ACT orders, wrong-answer counters, trust fill, MERCY preselect, Spare |
| `fight_timing` | test_game.c | Perfect window, full damage curve, charms × 3 modes, clamp, miss, pause/resume, off-grid cursor |
| `item_mercy_edges` | test_game.c | Refusals, single consumption, death restore, retreat re-snapshot, Vesper Back |
| `battle_state_safety` | test_game.c | Corrupted id/rows/HP/trust/turn/outcome/cursor/dodge bytes all fail closed |
| `attack_timeline` | test_game.c | Exact limits, trust discounts, volley ticks, clean ends |
| `combat_feedback` | test_render.c | Guidance, hints, rebuke, dodge labels, guard frame, HP repair, mercy-ready — incremental = cold |
| `strike_alignment` | test_render.c | A3: mint zone exactly 152..168, symmetric bands, marker placement |

**Result: 79 groups (58 logic/check + 21 render), 2,854 cold
paints.** ASan/UBSan unchanged
(`-fsanitize=address,undefined -fno-sanitize-recover=all`,
`-no-pie`); `gcc -fanalyzer` clean at `-O1` and `-O2`.

## 11. Resource measurements (15.3)

| Measure | 14.3 | 15.3 | Budget |
|---|---:|---:|---:|
| Native release program | 29,662 B | **29,787 B** | ≤ 30,500 B |
| Writable `.bss` | 381 B | **381 B** | ≤ 400 B |
| Largest stack frame | 52 B | **52 B** | ≤ 52 B |
| Test groups | 70 | **79** | ≥ 68 |
| Cold paints | 2,778 | **2,854** | — |

The three source changes cost **125 release bytes** (29,662 →
29,787), 713 bytes inside the target; static RAM and the largest
stack frame are unchanged. No heap, no new tables, no new persistent
state: `spawn()` adds one branch, `soul_begin()` one modulo, and the
stripe two constants. The save contract is untouched (`Player`
12 B, record 18 B, `SAVE_VERSION` 1, AppVar names, archive mask
`0x7f`, all seven ending conditions and their priority order).

## 12. Hardware and emulator limitations

All results above are **host** results (Linux gcc with the fake
GraphX/KeypadC/FileIOC under ASan/UBSan). The native programs were
compiled with the pinned CEdev v13.0 toolchain (`ez80-clang` SHA-256
`48be1659…`) and passed `tools/verify.py`; compilation is not
execution. **No CEmu run and no physical calculator test was
performed** — no permitted TI-OS ROM is available and the CEmu GUI
needs Qt packages this environment cannot install; no ROM was
downloaded. Keypad hardware, VAT, USB transfer and on-device timing
are **NOT TESTED**; the 30 Hz pacing claim remains a host
measurement. Host, native-compilation, emulator and hardware results
are never mixed in this report.
