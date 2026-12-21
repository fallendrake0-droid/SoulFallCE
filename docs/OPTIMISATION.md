# Optimisation, performance validation and hardware readiness (Phase 19)

Phase 19 profiled before it changed anything, optimised only where the
profile showed redundant work, and re-proved correctness afterwards.
**No content, format, timing or balance change was made**: the save
formats, the eight rooms, the combat tables, the 30 Hz default and the
renderer's incremental/two-page architecture are exactly 16.4's. The one
code change is the field ground fill described below.

## Baseline reproduction (Phase 18 re-measured)

A clean checkout of `f5212e1` was rebuilt with the pinned CEdev v13
toolchain before any edit, and every published number reproduced
exactly: release 30,568 B (`31a12192…`), debug 59,453 B (`82d2c77e…`),
`.text` `0x9647`, `.rodata` `0x4A4B`, `.bss` `0x180` (384 B), largest
`.su` frame 52 B (`save_write`), 100 test groups (76 check + 24
render) with 2,922 cold paints, ASan/UBSan clean, zero compiler
warnings. The optimisation work below starts from that baseline.

## Method: profile first

A host harness (`bench`) links the real `src/` modules against the test
fake GraphX (`tests/graphx.c`), which counts every pixel write
(`filled` = pixels passed to FillScreen/FillRectangle, `copied` =
pixels passed to blits) and every page swap, and runs 33 scenarios:
eight cold rooms, warm walks, a door transition, dialogue open/reveal/
close, each menu screen, each battle screen and the engine-test screen.

`filled`/`copied` are pixel counts, not timings: they are
hardware-independent and directly equal the work a real GraphX call
performs. The harness also prints host wall time, which is x86-only
and is **never** used as an eZ80 performance claim. All numbers in this
document that describe current behaviour are pixel counts from this
harness; every millisecond figure quoted anywhere in the docs for
phases 3–5 is a historical simulated-CEMu measurement, labelled as
such at the end of this document.

## What the profile showed

Cold full-room repaints dominated everything else by an order of
magnitude; warm frames were already near-minimal:

| Scenario (per frame) | Before | After |
| --- | ---: | ---: |
| Cold WOOD | 112,926 filled | **81,270** |
| Cold BEACH | 115,368 filled | **83,712** |
| Cold QUAY | 115,550 filled | **83,894** |
| Cold GROTTO | 117,770 filled | **86,114** |
| Cold LOCKS | 119,352 filled | **87,696** |
| Cold STAIR | 120,762 filled | **89,106** |
| Cold SHOAL | 120,852 filled | **89,196** |
| Cold CROWN | 125,316 filled | **93,660** |
| Door transition (full) | 112,926 filled | **81,270** |
| Dialogue close (full) | 115,368 filled | **83,712** |
| Warm walk east (steady) | 36 filled / 440 copied | unchanged |
| Warm walk diagonal | 146 filled / 550 copied | unchanged |
| Dialogue reveal tick | 0 filled / 377 copied | unchanged |
| Engine-test idle | 25.6 filled / 218 copied | unchanged |

Every full-field frame paints the floor twice: `ground()` started with
`gfx_FillScreen(t->floor)` (76,800 px) and the frame rim, HUD band and
footer immediately painted over 31,656 of those pixels on the same
frame. The rim strips, HUD and footer are drawn unconditionally on
every full field frame, so those 31,656 writes per cold room — about
27% of a full room repaint — bought nothing.

## The change: fill the floor, not the screen

`ground()` now fills only the walkable floor rectangle
(`rect(28, 37, 264, 171, t->floor)`, 45,144 px) instead of the whole
screen, keeping the four rim strips:

- ground base: 76,800 + 16,936 = 93,736 px → 45,144 + 16,936 =
  **62,080 px (−31,656, −33.8%)** per full field frame;
- a cold room repaint drops by exactly 31,656 px in every room
  (−27.4% to −28.0% of the frame total, see the table above);
- warm frames never called `ground()` and are byte-for-byte unchanged.

**Coverage is complete and provable.** On any full field frame the
final pixels come from: HUD `rect(0,0,320,23)` (y0–22, drawn by
`draw_world`), top rim `rect(0,23,320,14)` (y23–36), left/right rim
strips (x0–27 and x292–319 over y37–207), the new floor rectangle
(x28–291 over y37–207), bottom rim `rect(0,208,320,9)` (y208–216), and
the footer `rect(0,217,320,1)` + `rect(0,218,320,22)` (y217–239,
drawn by `field_footer`, which every `draw_field(true)` call reaches
with `redraw == FULL`). The six regions tile the 320×240 screen
exactly once with no gap and no overlap; wavelets, frames, seams and
detail lines are drawn afterwards as before, so the final framebuffer
is identical to the old fill-first order.

**Proof in the tests.** `compare()` repaints every sampled frame cold
and asserts byte equality against the incremental page *and* asserts
`!memchr(lcd, 0, PIXELS)` — a single unpainted byte anywhere fails the
suite. All 100 groups (76 check + 24 render) with 2,922 cold paints
pass, so the coverage argument above holds on every screen the suite
reaches.

## Candidates the profile rejected

- **Title backdrop split-fill** (`beacon()`): the same overdraw exists
  (≈23.5k px of the FillScreen land under the horizon bands and
  water), but covering it needs two extra `rect()` calls. One such
  replacement already cost +24 debug bytes in `ground()`; two more
  would push the debug build to ≈59,501 B, over the 59,500 B hard cap,
  to save pixels on a screen that repaints only at boot and on return
  to title. Rejected on measured size evidence.
- **Warm render paths**: steady walking costs 36 filled / 440 copied
  px per frame (sprite patch + prompt strip). There is no redundant
  work to remove; the incremental redraw and two-page reuse are what
  keep these numbers low and were preserved untouched.
- **Battle screens**: the entry frame's full fill is the real
  backdrop (the command panel is transparent over it); frames with a
  previous battle scene already clear only their own panel region
  (`rect(14,96,292,86)` or `lower_sky()`), and RESPONSE inherits via
  a 47,360-px region copy rather than a full-page copy. No
  full-screen waste remained.
- **Game loop and timing**: `engine_run` executes exactly one
  `game_step` per iteration with no catch-up loop; `timing_finish`
  keeps the fractional carry accumulator, the bounded 16,384-poll
  loop, the 32-bit wrap confirmation and "drop the debt, never run
  catch-up updates". Profiled idle cost is 25.6 filled px per frame
  (the live engine-test counter). Nothing was changed here — the
  established behaviour is the evidence that it is already minimal.
- **Memory**: the whole game uses 384 B of writable static data with
  no dynamic allocation; there is nothing to shrink without touching
  the frozen formats.
- **Compiler flags**: no `-O2`/LTO/flag change was made; the size and
  frame numbers below are from the same pinned CEdev v13 flags as
  16.4.

## Validation

| Check | Result |
| --- | --- |
| `make test` (ASan + UBSan, host) | 100 groups (76+24), 2,922 cold paints, clean |
| GCC `-fanalyzer` `-O1` + `-O2`, 16 host files | 32/32 runs, 0 warnings |
| `make release` / `make debug` logs | 0 warnings, both `[verified]` |
| Release `.8xp` | 30,569 B, sha256 `2e006da4419043dfd9721d118accf58a092a08f12e2d70ebc0c0c68484dcde3e` |
| Debug `.8xp` | 59,477 B, sha256 `a38211a9e90ae6e0321a8c7a9b7756531636c26156f8bdb917a32aad69f9d39f` |
| Sections | `.text` `0x965F` (+24 B), `.rodata` `0x4A4B` (unchanged), `.bss` `0x180` (384 B, unchanged) |
| Largest `.su` frame | 52 B (`save_write`), 57 frames > 0 — unchanged |

| Budget | Preferred | Hard | Actual |
| --- | ---: | ---: | ---: |
| Release size | ≤ 30,568 | ≤ 31,200 | **30,569** (+1 over preferred, hard met) |
| Debug size | ≤ 59,453 | ≤ 59,500 | **59,477** (+24 over preferred, hard met, 23 B headroom) |
| `.bss` | ≤ 384 | ≤ 400 | **384** |
| Largest frame | ≤ 52 | ≤ 52 | **52** |

The size deltas are the cost of the optimisation itself: replacing the
one-argument `gfx_FillScreen` call with the five-argument `rect()` call
adds 24 bytes of call setup (measured directly; a raw
`gfx_SetColor` + `gfx_FillRectangle_NoClip` pair was tried and was
worse at +28/+7). The trade buys −31,656 pixel writes on every full
field frame — the game's most frequent expensive frame — for +1 B
release and +24 B debug, all hard budgets met.

## Hardware-readiness audit

**`autotest.json`.** The four placeholder CRCs (`paused`, `map`,
`mapBack`, `saveRow`) were audited: they were introduced in Phase 5
when native CEmu runs became impossible, and they cannot be recaptured
without a real TI-OS ROM run, which this environment cannot perform
(no ROM, no CEmu, no USB tools). All four are now explicitly marked
`CRC UNVERIFIED: 00000000 placeholder, recapture only from a real ROM
run` in their descriptions — they were **not** guessed or zero-filled
from host output. The `map` description claimed "seven nodes"; the
source has eight (`enum RoomId` lists BEACH…SHOAL with `ROOM_COUNT`,
and `atlas_nodes[ROOM_COUNT][2]` carries a one-node-per-room static
assert), so the description now reads **eight nodes**.

**NOT TESTED this phase** (environment: `AUTOTESTER_ROM` and
`AUTOTESTER_LIBS_DIR` unset, `lsusb` and CEmu absent):

- `make test-rom` (the `docs/BUILD.md` cemu-autotester procedure);
- any CEmu run, simulated-OS or otherwise;
- physical hardware: launch under TI-OS, USB transfer, keypad feel,
  real VAT/flash behaviour, on-device timing.

**Manual hardware checklist** (for the first environment with a
calculator or the user's own ROM dump):

1. `export AUTOTESTER_ROM=/path/to/your/ce-dump` and `make test-rom`;
   replace the four `00000000` hashes with the captured CRCs and drop
   the UNVERIFIED markers.
2. `make release`, send `bin/SOULFALLCE.8xp`, launch under TI-OS —
   the title must render with no stale pixels.
3. New Game → Wreck Beach: full room repaint complete (floor, rim,
   HUD, footer — no gaps, no leftover title pixels).
4. Walk in four directions (warm frames smooth), pass a door (full
   repaint of the new room), open and close a dialogue.
5. Pause → Map → back → Save → Continue round trip after a relaunch.
6. One full battle: entry, command, ACT, strike bar, dodge, response.
7. Engine test: counter idles at 30 Hz; pause/resume keeps it.
8. Return to title and confirm `Endings n/7` and Continue state are
   truthful.

## Measurement provenance

- **Current (Phase 19):** pixel counts from the host fake-GraphX
  harness, sizes from pinned CEdev v13 release/debug builds, frames
  from `-fstack-usage`, sections from `bin/SOULFALL.map`. These are
  the only numbers in this document presented as current.
- **Historical (phases 3–5, simulated 48 MHz CEmu, never re-measured
  since):** the ~19.9 ms full-room redraw, the 65.7 ms baseline and
  every other millisecond figure in `GRAPHICS.md`, `MOVEMENT.md` and
  the `ENGINE.md` timing tables. They describe earlier builds on a
  simulator, not this build and not hardware; the current build's
  wall-clock cost on an eZ80 is unknown until the checklist above
  runs.
