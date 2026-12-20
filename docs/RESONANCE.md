# The Glass Song — Tideglass resonance in Glass Shoal

**Version 13.2** adds one optional puzzle inside the room Phase 12
already shipped: the **Glass Song**, played across three glass
stations in **Glass Shoal** while wearing **Tideglass**. Completing it
sings the shore permanently and grants **+2 maximum HP, restored
immediately**. There is no ninth room, no seventh keeper, no seventh
ending, no new charm and no new game mode. Everything Phase 11 and
Phase 12 shipped — the eight room ids, the six keeper ids, the six
ending ids, `daybreak_ready`'s five conditions, the optional Morrow
encounter, the 18-byte checkpoint and the six-bit archive — is
unchanged.

**Version 14.2** then builds on the song: the resonance bit, together
with Morrow spared, becomes the pair of conditions that lifts the final
choice to the new seventh ending **TIDELIGHT**. The reward, the
puzzle and every Phase 13 rule stay exactly as they are — see
[TIDELIGHT.md](TIDELIGHT.md).

## The three stations

Glass Shoal gains three `Stamp`s, appended after the existing scenery
so every earlier id keeps its meaning:

| Stamp kind | Tile | Target name | Screen rect (room + 32/+40 origin) |
| --- | --- | --- | --- |
| `POOL_KEEL` (18) | (3, 3) | Keel Pool | (80, 88)–(96, 104) |
| `POOL_LANTERN` (19) | (7, 5) | Lantern Pool | (144, 120)–(160, 136) |
| `SHORE_DAWN` (20) | (13, 3) | Dawn Shore | (240, 88)–(256, 104) |

`EXIT_W` moves to 21; the exit sentinel is still the first value
`tile >= EXIT_W` in every test and in `interact()`, so a station id can
never be mistaken for a doorway (`nearby()`, `walk_to()` and the door
audit all keep that boundary). Each station sits on its own free tile
that `geometry()` proves non-overlapping and reachable from a
neighbour; none is standable, and the interaction is the ordinary
`2nd` press from an adjacent tile through `interact()` →
`resonance()`.

## Prerequisites — `resonance_ready()`

The whole rule is one pure helper in `world.c`, evaluated on every
puzzle interaction, failing closed and never writing the `Player` it
reads:

1. `game.p.room == SHOAL`;
2. `(progress & MEMORY_FLAGS) == MEMORY_FLAGS` — **all three memory
   Echoes** carried (Keel, Lantern, Dawn);
3. `charm == TIDEGLASS` — the fourth charm, unlocked by those same
   Echoes;
4. `!(progress & SHOAL_RESONANCE)` — the song has not been sung.

**Morrow's state is irrelevant**: unresolved, defeated or spared all
behave identically. Nothing else is read — not difficulty, not HP, not
stock, not caches, not the letter, not the chimes, not any ending
flag. A missing prerequisite produces a dialogue that names the
missing requirement ("Carry all three Echoes.", "Wear Tideglass, then
sing."), resets the sequence to zero and mutates nothing.

## The sequence

A transient **`Game.shoal_step`** (`uint8_t`, 0/1/2, beside `facing`
and `walk`, never in `Player`, never saved, no new AppVar) tracks the
order:

- **Keel → Lantern → Dawn.** The correct station advances the counter
  by exactly one step; any other station scatters it back to 0 with
  "The note scatters. Begin again at Keel Pool."
- **Lifetime.** The counter survives dialogue, pause/resume, the
  Morrow battle and the return to the Shoal. It resets on leaving the
  room (any `cross()`), on New Game, on the title screen and when
  Continue loads a checkpoint — every load starts a fresh sequence at
  zero, and entering the Shoal always begins at zero. `screen()` does
  **not** reset it, so a battle return keeps a partial song. Values
  above 2 are clamped before they can index anything.
- **Switching charms mid-sequence** (Tideglass → Shell/Lens/none)
  makes the next puzzle interaction reset and explain.

The board clue on the Glass Shoal sign (two pages, `\f`) reads:

> The pools hold what the tide forgot. Morrow keeps them. Two pools
> and one pale shore.
>
> Keel first. Then Lantern. Dawn is last. Wear Tideglass and let every
> Echo answer.

## The reward

On Dawn at step two, once, forever:

```c
progress |= SHOAL_RESONANCE;              /* BIT(7), previously reserved */
hp = min(hp + 2, max_hp());               /* max_hp now includes the +2 */
shoal_step = 0;
```

- `#define SHOAL_RESONANCE BIT(7)` — the previously reserved progress
  bit 7, now the **only** bit outside `CACHE_ROOMS | MEMORY_FLAGS`.
  `PROGRESS_FLAGS` becomes `0xff`; five `_Static_assert`s in `world.c`
  pin the exact bit, the unchanged cache/memory masks, the non-overlap
  and `PROGRESS_FLAGS == 0xff`. Bit 7 is **not** a new save field —
  it lives in the same progress byte at offset 8 of the same 12-byte
  `Player`.
- `max_hp()` = `20 + 2 * count_bits(cleared) + (resonance ? 2 : 0)`
  using the existing keeper ladder; the +2 HP are restored
  immediately, capped at the new maximum, never reducing current HP
  and never exceeding it.
- The grant is **verified-not-already-complete → set once**, so it is
  permanent, once-only and non-farmable: further interactions with
  any station answer "All three answer together." and change nothing.
- Morrow stays optional and the original Keeper HP bonus is
  untouched; the +2 stacks after it like any ladder step.

## Save compatibility

The checkpoint format does not move: 12-byte `Player`, progress byte
at offset 8, 18-byte record, `SAVE_VERSION` 1, `SFCEVA`/`SFCEVB`,
CRC, alternating writes, the Tideglass/Shoal/Morrow validation gates
— all byte-identical rules. The progress byte simply gained a meaning
for its seventh bit:

- **Write/read gate:** bit 7 is accepted only when all three Echoes
  are carried **and** Vesper is resolved (`cleared & BIT(VESPER)` —
  defeated or spared). Morrow may be unresolved, defeated or spared;
  the equipped charm and the current room are never checked for the
  flag, so a completed song validates anywhere.
- **Handcrafted 12.2 fixtures** (bit 7 clear) load byte-for-byte and
  re-encode to the same 12 payload bytes — only the serial and its
  CRC move, exactly as on every write since 1.0.
- **One-way downgrade:** 12.2 → 13.2 is supported (every 12.2 record
  validates here); a 13.2 record **with bit 7 set** is rejected by
  12.2 and older binaries because their mask stopped at `0x7f`. No
  older binary reads a bit-7 checkpoint — that claim is never made.

## Journal and visuals

The Field Journal gains one line in the empty band at y≈147 (keepers
end at y133, Echoes begin at y158): the label **Shoal** in lilac at
x196 and a right-aligned **Quiet**/**Sung** word (gold/mint) ending at
x280, sized with `gfx_GetStringWidth()`. It is read-only, derives
from `progress`, works in every room, and moves no existing row — the
renderer's `IVORY` band probe at y142–157 still reads zero.

The stations are drawn with compact GraphX primitives only — no new
art ids, sprites or background bytes — in three states derived
**solely** from `shoal_step` + `SHOAL_RESONANCE` (never from a second
copy of drawing state):

- **dormant:** night frame, sea fill, surf strip, haze glint (pools);
  lilac frame, foam fill, gold sun (shore);
- **lit:** a sun star on Keel (step ≥ 1) or Lantern (step ≥ 2);
- **sung:** gold frames and mint stars everywhere, the shore's sun
  turned sun-yellow — permanent once bit 7 is set.

Existing art ids, sprite hashes, the Morrow portrait, the shore-bird
and every scenery stamp are untouched.

## Endings, archive and DAYBREAK

All six older endings keep their exact meanings; Phase 14 appends
**TIDELIGHT** (id 6, `ENDING_COUNT` 7, `ARCHIVE_VALID_MASK` `0x7f`,
the same seven-byte record) whose conditions are Daybreak's five
**plus** Morrow spared **plus** this resonance — so the Glass Song now
contributes to one ending without ever becoming a DAYBREAK
requirement. `daybreak_ready()` still reads exactly the five Phase 11
conditions and **ignores resonance**. Every ending was replayed
through the real final choice with bit 7 set: DAYBREAK, WATCH,
REMEMBRANCE, ECHO, SILENCE and CHORUS all answer exactly as before,
and full completion now answers TIDELIGHT.

## Tests (79 groups, 2,854 cold paints)

(Phase 15 grew the suite from 68 to 70 groups — the two audit-fix
regression groups, cold paints unchanged; Phase 16 added the seven
combat check groups and two combat renderer groups, taking the suite
to 79 groups and 2,854 cold paints — see
[PLAYTEST_AUDIT.md](PLAYTEST_AUDIT.md) and [COMBAT.md](COMBAT.md))

The 55 Phase 12 groups are preserved untouched (one mandated pin
update: the progress-byte sweep's `0x7f` expectation became `0xff`
now that bit 7 is legal with its prerequisites). Six new groups
(Phase 14 later grew the suite to 68 groups and 2,778 cold paints
with the seven Tidelight groups — see [TIDELIGHT.md](TIDELIGHT.md)):

- **`resonance_rules`** — the runtime bit contract beside the static
  asserts, `resonance_ready` over all eight Echo combinations ×
  Morrow states × charm × room × already-sung, purity (no Player
  writes), NULL, and the real final-choice matrix with bit 7 for all
  seven endings (Phase 14 grew it from six) plus `daybreak_ready` with
  and without the flag;
- **`resonance_sequence`** — real field interactions: wrong-order
  scatters, one-step advances, restart-at-Keel, fail-closed
  prerequisites with the messages, charm switching mid-sequence,
  Morrow unresolved/defeated/spared parity, the one-time grant and
  no Player mutation beyond progress bit 7 and HP;
- **`resonance_reward`** — exact +2 maximum and current HP at three
  HP levels, capping at the new maximum, the keeper ladder including
  Morrow, save/load round-trip of the extra maximum, and rejection of
  HP 0 and HP above the new cap;
- **`resonance_state`** — the transient counter across dialogue,
  pause/resume, a real Morrow retreat, room crossings, New Game, the
  title and Continue; `screen()` preserving it; the
  impossible-counter clamp; partial progress never reaching `Player`;
- **`resonance_save`** — the handcrafted 12.2 fixture loading
  unchanged, payload-identical re-encoding, bit 7 accepted only with
  all three Echoes and Vesper (both directions), Morrow optional,
  charm/room never checked, every older invalid combination still
  rejected, the 12.2 `0x7f` mask excluding bit 7, and the archive
  slots untouched by checkpoint writes;
- **`resonance_view`** — dormant/lit/sung station probes, the clue's
  two pages and the requirement dialogs, the HP meter's new bar, the
  journal Quiet/Sung line with the `IVORY` band still zero, and
  byte-identical cold repaints for every frame.

All 61 groups run under AddressSanitizer and UndefinedBehaviorSanitizer;
GCC's static analyzer reports nothing at `-O1` and `-O2`.

## Budgets (13.2)

| Measure | 12.2 | 13.2 | Budget |
| --- | --- | --- | --- |
| Release (transfer) | 28,417 B | **29,142 B** | ≤ 29,500 B |
| Debug (transfer) | 55,132 B | 56,572 B | — |
| Writable static data | 380 B | **381 B** | ≤ 400 B |
| Largest stack frame | 52 B | **52 B** (`save_write`) | ≤ 52 B |
| Test groups | 55 | **61** | ≥ 60 |
| Cold paints | 2,651 | **2,724** | — |

The single byte of static RAM is `Game.shoal_step` — the only new
in-memory state in the phase.
