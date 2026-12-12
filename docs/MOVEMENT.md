# SoulFallCE 4.2 — Movement, directional sprites and field interaction

**Phase 4** gives the player a face and a stride: the hero now turns to
face where they are going, animates only while actually moving, and turns
toward whatever they are about to read or open. Everything below runs on
the existing seven-room world, collision, transition and interaction code —
none of it was rebuilt. All native numbers are from the simulated 48 MHz
CEmu core with a simulated OS call layer; **no physical calculator and no
TI-OS ROM were used**, and nothing here is a hardware timing guarantee.

## 1. Facing

- The player has a four-way facing — `WEST`, `EAST`, `NORTH`, `SOUTH`
  (the existing `enum Direction`) — stored as one byte in `Game`
  (`game.facing`), **not** in `Player`. It is transient runtime state:
  the save format is byte-for-byte unchanged (still exactly the 12
  `Player` bytes, `_Static_assert`ed in `save.c`), and 1.0/1.1/2.1/3.1/3.2
  save files load without modification.
- **New game** starts facing south. **Continue** (any version's save)
  also starts facing south with the animation idle: a loaded game has no
  facing history, and south is the sensible default.
- Facing rules, evaluated every step that has movement input, in order:
  1. a direction **newly pressed** that step wins (horizontal wins if
     both axes were newly pressed);
  2. otherwise a steady hold **keeps its facing axis** while that axis
     still contributes movement — holding a diagonal does not flicker
     between directions;
  3. otherwise a pure single-axis move **re-faces** when the facing axis
     stops contributing (e.g. you face east, release east, and only up
     remains — you now face north).
- **Opposing keys cancel their own component** (L+R ⇒ no horizontal
  movement, U+D ⇒ no vertical,3-way and 4-way combinations reduce to the
  surviving axis). The facing only changes from a component that actually
  contributes.
- Pressing into a wall still **faces the attempted direction**; the
  position does not change. Releasing every key keeps the last facing.
- **Interaction** turns the player toward the target: pressing `2nd`/
  `ENTER` on a stamp (read, Pip, Fen, chest, bell, keeper…) faces the
  centre of that stamp — horizontal wins ties — and the dialogue it opens
  resets the walk cycle. The empty-field lamp hint does not turn the
  player (there is no target).
- **Doorways:** pressing into an open exit faces the travel direction
  *before* crossing, and `cross()` never changes facing itself, so the
  facing is correct in the new room on arrival. A locked gate faces the
  door and opens its prompt without moving.

## 2. Directional sprites

- Seven new16×16 plain sprites were appended to the existing `art.c`
  table (after `DRAGON`, outside the `LIGHT..LAMP` RLET branch — plain
  '.'-transparent encoding, no runtime conversion, no external loader,
  no second sprite engine):

  | id | frame |
  |----|-------|
  | `HERO` | south idle (the original sprite, unchanged pixels) |
  | `WALK_S` | south stride |
  | `HERO_N` / `WALK_N` | hood back, plain tunic (no face, no buckle gem) |
  | `HERO_W` / `WALK_W` | profile facing left, single eye, lantern leading |
  | `HERO_E` / `WALK_E` | profile facing right (mirror of west) |

- Every frame keeps the original's hood, gold band, glowing eye treatment,
  red scarf, teal tunic and gold lantern, so all eight frames read as the
  same protagonist. `draw_field()` picks the frame from
  `game.facing` (masked to the four valid values) and
  `(game.walk >> 2) & 1` through a static `const` table — eight bytes of
  rodata, no allocation.
- The old parity bob (`y + ((old_x+old_y)>>3 & 1)`) was removed: it was
  an artefact of the single-sprite era and fought the new walk cycle.
- Title art is unchanged: the2× `HERO` at the bottom of the title screen.

## 3. Walking animation

- `game.walk` is a single byte outside `Player`, incremented **only when
  the position actually changes** and reset to0 whenever the player is
  idle, blocked, or any scene change runs `screen()` (dialogue, pause,
  battle, transitions all start the next cycle from idle).
- The displayed frame is `(walk >> 2) & 1`: one frame per four movement
  steps — **7.5 Hz at the 30 Hz step rate** — so the cycle is independent
  of render speed, has no random elements and cannot flicker.
- Idle pose = the direction's `HERO_*` frame (recognisable in all four
  directions); stride pose = the matching `WALK_*` frame (feet apart).
- No dynamic allocation, three transient bytes total.

## 4. Movement and diagonal speed

- Cardinal movement is unchanged: **two pixels per step**, axis-separated
  through `can_stand()`, validating the final position every update.
- **Diagonals no longer move (2,2).** A diagonal step moves exactly one
  axis — two pixels, the same path length as a cardinal step — alternating
  between the axes (a one-bit phase that resets whenever both axes are
  not pressed). Ten diagonal steps therefore cover the same 20 pixels ten
  cardinal steps would, with integer arithmetic only: no floats, no
  division, no fixed-point accumulator.
- **Wall sliding keeps full speed:** if the axis whose turn it is is
  blocked, the other axis moves in the same step. Pressing diagonally
  into a wall moves two pixels along the wall on *every* step, exactly
  like the old code, and the phase keeps alternating so open-space pacing
  stays deterministic.
- The old `if (game.redraw) return;` proof in the doorway check is gone:
  `cross()` now returns an explicit `bool` (false when sealed or locked)
  and the caller decides. The redraw flag is no longer gameplay evidence.

## 5. Collision and footprint

- `can_stand()`'s 10×10 footprint and the x∈[8,248], y∈[8,152] bounds are
  unchanged — the entire geometry suite (`tests/test_game.c: geometry`)
  still proves every map rectangle, solid tile and doorway.
- Axis-separated sliding, no corner clipping or tunnelling: each candidate
  position is validated in full before it is committed, and the diagonal
  fallback only ever attempts complete footprint moves.

## 6. Input summary

| Input | Effect |
|-------|--------|
| One direction held | move2 px/step, face that direction |
| Two adjacent directions | controlled diagonal:1 axis/step, alternating,2 px each |
| Opposing directions | cancel that axis; the other axis still moves |
| Direction tapped mid-hold | facing follows the new key for as long as it contributes |
| Pressed into a wall | no move, no animation, face the attempt |
| `2nd`/`ENTER` | face the target, then interact (or the locked-door prompt) |
| Any key released to none | walk cycle resets; facing is kept |

## 7. Room transitions

All twelve Beach↔Locks, Locks↔Quay, Quay↔Wood, Quay↔Grotto, Quay↔Stair
and Stair↔Crown crossings behave as before — same spawn coordinates
(x = 248/8, y = 152/8, all ≡ 8 mod 16) — plus the facing of travel.
`door()` in the host tests now asserts the facing after every crossing,
so all twelve doors are checked for it on every route replay. Locked
doors (east of Locks, north of Quay, north of Stair) still fail closed
with their prompt and no movement; `cross()`'s result is what the code
relies on.

## 8. Memory and size (measured, Debian build, CEdev v13)

| Item | 3.2 | 4.2 |
|------|-----|-----|
| Release `.8xp` | 23,110 B | **23,808 B (+698)** |
| Release raw / text / rodata | 41,653 / 27,265 / 13,709 B | **44,394 / 28,164 / 15,551 B** |
| Debug `.8xp` | 42,925 B | 45,666 B |
| Writable static (BSS) | 360 B | **363 B (+3: `facing`, `walk`, pad)** |
| Peak stack (CEmu, release) | 191 B | 191 B |

The +698 transfer bytes are the seven sprite bitmaps (~1.8 KB raw rodata,
compressed by ZX0), the small facing/animation code and the version tag;
the whole game still sits far under the 26 KB target. Static RAM stays
well under the 512 B budget (363 of 512 used).

## 9. Performance (simulated 48 MHz CEmu,48 MHz core, OS call layer)

| Measurement | 3.2 | 4.2 |
|-------------|-----|-----|
| Warm field motion frame, mean / max | 1.034–1.040 / 13.5 ms | **1.036–1.040 / 13.5 ms** |
| Warm field render work, mean | 0.293 ms | 0.318 ms (stride frames draw ~7% more opaque pixels) |
| Cold full room, mean | 19.864 ms | 19.1–19.8 ms |
| Step interval (30 Hz target) | 33.333 / 33.37x ms | 33.333 / 33.37x ms |
| Engine test render / step (30 Hz) | 1.376 / 33.333 ms | 1.298–1.375 / 33.333 ms |

Battle, strike, dodge and door timings are unchanged within noise. Nine
route replays (CHORUS, ECHO, SILENCE, NIGHT WATCH plus demo, survey,
shifts, bruise, retry) matched the 3.2 reference's live state on **every
sampled step**; the only pixel differences are the player's patch box
(the new frames) and the version text — all explained.

## 10. Tests

`make test` now runs **23 host groups** under ASan/UBSan (the original
21 plus two):

- `movement()` — facing rules (press priority, axis retention, opposing
  cancellation), two-pixel cardinal steps, the16-step diagonal pacing
  proof (32 px, grid-aligned, matching a footprint-checked simulation),
  wall-slide full speed, stuck-key behaviour, interaction facing, door
  facing, locked-gate failure and Continue's south default.
- `faces()` — all four directions × all eight walk-counter values drawn
  by the real field renderer and compared pixel-by-pixel against the
  authored frames (opaque pixels only; terrain behind the transparent
  corners is room art).

The route suite additionally asserts the facing after every one of the
door crossings it performs. `tests/test_render.c`'s asset hashes now pin
all 25 sprites (18 + 7).

## 11. Limitations

- Facing and animation are **not saved**: a save written mid-stride
  reloads facing south, idle. This is intentional (see §1); changing it
  would break the save format.
- Four directions only — there is no diagonal sprite; a held diagonal
  shows the facing axis per §1.
- The walk cycle runs at a fixed7.5 Hz tied to the 30 Hz step rate; it is
  not configurable and does not run in menus, dialogue, pause or battles.
- CEmu numbers are simulated. No physical TI-84 Plus CE was available
  for this phase.
