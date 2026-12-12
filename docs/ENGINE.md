# SoulFallCE 5.2 — renderer, movement, world map, engine and measurements

**Target:** TI-84 Plus CE, eZ80, TI-OS 5.3.6.0022, 320×240 colour LCD and physical keypad. [Build and test on Debian](BUILD.md) · [Controls](../README.md#play) · [Engine test](../README.md#engine-test)

**Results:** 23,808-byte release (3.2: 23,110), 363 bytes of writable static data for the whole game, 23 Linux test groups passed, a four-direction player with a walk cycle that holds the 30 Hz pacing (33.333 ms mean step), and a renderer that still draws a full room in about 19.9 ms mean instead of 65.7 ms. The native program was exercised in the CEmu core **with simulated OS calls**, not on a TI-OS ROM or a physical CE. The 30 Hz target is not a hardware performance guarantee. Movement rules and sprite details are in the [Phase 4 report](MOVEMENT.md); renderer measurements are in the [Phase 3 report](GRAPHICS.md).

## Baseline and scope

The fetched `main` at `32bc39c` contained only a README heading. The working branch already included the playable Tide Bell adventure and these verified baselines:

| Revision | What was present | Clean checks before this revision |
| --- | --- | --- |
| `7c4b172` · [1.1](../release/SoulFallCE-1.1.zip) | [Phase 1](AUDIT.md) game and save format | 8 Linux groups; native release and debug; 19,548-byte release matched the ZIP |
| `3941624` · [2.1](../release/SoulFallCE-2.1.zip) | Phase 2 runtime and live Engine test | 12 Linux groups; native 20,604-byte release and 39,006-byte debug; release matched the ZIP |
| `b18c360` → `arena/f376d9c7` · [3.2](../release/SoulFallCE-3.2.zip) | Phase 3 renderer, deferred page sync and scene optimisation | 21 Linux groups; native 23,110-byte release and 42,849-byte debug; 16,667 sampled frames matched 3.1 except the version pixels |
| `arena/f376d9c7` · [4.2](../release/SoulFallCE-4.2.zip) | Phase 4 directional player: facing, walk cycle, controlled diagonals | 23 Linux groups; native 23,808-byte release and 45,666-byte debug; nine route replays matched 3.2 live state on every step, with only the player patch box and version text differing on screen |
| `arena/f376d9c7` · [5.2](../release/SoulFallCE-5.2.zip) | Phase 5 in-game world map: six-row field pause menu, `ATLAS` scene, live locks and keeper lights | 25 Linux groups; native 24,684-byte release and 47,356-byte debug; four-route and save assertions preserved from 4.2; native CEmu/ROM runs blocked this phase (no TI-OS ROM on permitted hosts) |

The ZIPs, packaged inputs and five transfer checksums were checked before development. **[VERSION](../VERSION) advances from 2.1 to 3.1 (+1)** for new functionality: the test panel now has its own pause/resume path and a ninth physical control. This is still Phase 2. No new adventure content, graphics framework or save format. **VERSION then advanced from 3.1 to 3.2 (+1)** for the renderer and scene optimisation work reported in [GRAPHICS.md](GRAPHICS.md), **from 3.2 to 4.2 (+1)** for the directional player — facing, walking animation and diagonal pacing — reported in [MOVEMENT.md](MOVEMENT.md), and **from 4.2 to 5.2 (+1)** for the in-game world map reported in [MAP.md](MAP.md). No new story, encounters or save format in any step: the transient facing and walk bytes live outside `Player`, the checkpoint format is unchanged, and the map is read-only with no persistent state of its own.

## One frame, one owner

[main.c](../src/main.c) checks the eZ80 ABI and configured rate at compile time. [engine.c](../src/engine.c) rejects double initialisation, invalid rates and a run without an active, freshly booted engine. It validates timing before taking over the LCD. `main` pairs every successful init with shutdown, including after a failed run. Shutdown enters `EXIT`, calls `gfx_End` once and clears the active flag. The [GraphX API](https://github.com/CE-Programming/toolchain/blob/v13.0/src/graphx/graphx.h) gives `gfx_Begin` and `gfx_End` no return value. Library loading and errors before `main` belong to the loader.

1. **Input.** [input.c](../src/input.c) calls `kb_Scan` once and reads [KeypadC](https://github.com/CE-Programming/toolchain/blob/v13.0/src/keypadc/keypadc.h) groups 1 (2nd, MODE, DEL), 6 (ENTER, CLEAR) and 7 (arrows) once each. The first scan seeds held keys without launch edges. A menu consumes presses; movement consumes holds. `OK` combines the two confirm bits for one action. No release waits, repeats or arbitrary delays.
2. **Update.** [game.c](../src/game.c) dispatches one scene per step. `BOOT` checks for a checkpoint and enters `TITLE`. The last menu row enters `TEST`. `MODE` toggles `TEST` ↔ `PAUSED` with `resume == TEST` and no menu cursor. In either state, CLEAR takes priority over DEL, then MODE. CLEAR exits; DEL restores the test row on the title. Adventure pauses retain their own scene and cursor. `screen` clears the prior cursor and transient notice. There is no second state machine or nested loop.
3. **Render only if dirty.** [render.c](../src/render.c) uses the existing GraphX pages. The test draws its background once. Its normal update copies a 64×8 counter and only changed 42×22 key lights. A pause transition replaces two text bands (232×8 and 120×8), not the whole panel. Both pages retain the last displayed counter while paused. Key lights still update, but an idle paused panel does no drawing. `gfx_PrintUInt` handles all eight CE frame digits without a formatting buffer. The debug delta display and drawing assertions are absent from release. Phase 3 reworked the adventure draw path — see [GRAPHICS.md](GRAPHICS.md): full redraws paint only uncovered content, each page keeps its own trail, pen and menu history so a swap can return to a still-valid page, and the whole-page LCD copy is deferred until a draw actually needs the other page. The one-owner, render-only-if-dirty rule is unchanged.
4. **Timing.** [timing.c](../src/timing.c) commits one completed frame, elapsed ticks and the measured interval including any wait. Timing continues during pause, so the displayed frame jumps forward on resume. Overruns start a fresh budget at the observed time. There is no backlog, variable-distance update or catch-up burst.

A bad scene or resume target yields `false` from `game_step`, distinct from a normal quit. Neither path draws or waits on the exit step. `main` returns 0 on normal exit and 1 on failure. The same row limits govern navigation, dispatch and resume. Resuming can draw immediately, so checks include the saved cursor, field and text prerequisites, and [encounter table indices](../src/battle.c) before handing control back. These are targeted state checks, not protection against arbitrary RAM or pointer corruption.

### Four-byte input snapshot

`MODE` and `CLEAR` both use bit 6, but in **different** hardware groups. [input.h](../src/input.h) keeps a byte-wide bank for the eight original keys and a second for MODE. Only ENTER changes bit positions. For each bank, `changed = previous ^ held`, `pressed = changed & held` and `released = changed & ~held`. Only `held` and `changed` need storage. No second scan or global history is needed.

In an isolated v13 comparison, the initial three 16-bit masks needed six bytes, multiple shift/AND helpers and a 12-byte `input_scan` stack frame. The two-bank version needed four bytes, a 3-byte frame and no 16-bit mask helpers. Mean scan-to-update time in the simulated test went from 1.334 to about 1.298 ms. A separate check of generated assembly confirmed the two encounter bounds use one table-address multiply, not two.

## Why 30 updates/s?

Before the original Phase 2 rate selection, 133 short 1.1 beach walking redraws averaged 0.732 ms in simulation; a full beach redraw took 60.822 ms. [Earlier route measurements](AUDIT.md#regression-and-timing-evidence) also showed that walking and dodging fit a 33.3 ms budget while some transitions exceed even 50 ms. The new measurements below support retaining **30**. `make FPS=20` through `make FPS=30` select integer targets; lower values also slow the existing frame-based game.

The v13 [CRT](https://github.com/CE-Programming/toolchain/blob/v13.0/src/crt/crt0.src) sets timer 1 counting up at 32,768 Hz. [`clock()`](https://github.com/CE-Programming/toolchain/blob/v13.0/src/libc/clock.src) uses the SDK's [two-sample read](https://github.com/CE-Programming/toolchain/blob/v13.0/src/ce/atomic_load_increasing_32.src). The engine adds no interrupt handler, timer reservation or CPU speed change. The quotient and remainder are calculated once at startup. At 30 Hz, 22 intervals of 1,092 ticks plus eight of 1,093 yield exactly 32,768 ideal ticks. Both addends of the fractional carry are below 30. No floating point or per-frame division.

- **Wrap:** frames use native unsigned arithmetic (24 bits on CE). The clock, elapsed ticks and delta are unsigned 32-bit values, wrapping in about 36.4 hours. Subtraction tolerates rollover if a single interval is shorter than one full wrap. At rollover v13 can choose a torn second sample, e.g. `0x00ffffff`. The runtime confirms a wrap before accepting it; normal frames do not need that extra read.
- **Wait:** this is a bounded **active wait**, not a power-saving sleep. The CRT and KeypadC disable interrupts, so `halt` is not a safe delay. The [SDK sleep helper](https://github.com/CE-Programming/toolchain/blob/v13.0/src/ce/sleep_common.src) also polls, using an absolute deadline. SoulFallCE polls elapsed ticks. At 48 MHz even 50 ms is 2.4 million cycles; the v13 clock read alone takes at least 281 cycles under the SDK's RAM assumptions. The 16,384-iteration ceiling leaves margin. A bad rate, zero interval or stalled timer returns failure rather than running unpaced or waiting forever. Normal keypad and display hardware operation is still required.

## Native build and memory

Debian 12 x86-64, GNU Make 4.3, Python 3.11.2, GCC 12.2 for host tests. Native: [CEdev v13.0](https://github.com/CE-Programming/toolchain/tree/v13.0), `ez80-clang` 15.0.7, fasmg `g.ktge`, `convimg` `f42fcf83`, `convbin` `a94dd4c3`. The [configuration](../tools/ce.mk) uses the SDK headers, CRT, linker script and only the FileIOC, GraphX and KeypadC stubs. `convbin -n SOULFALLCE` rejects a ten-character TI variable name. CEdev's `TARGET8XP` creates the requested `SOULFALLCE.8xp` directly while `NAME` keeps the protected program `SOULFALL` in RAM (type `06`, native marker `EF 7B 00`).

**SDK provenance:** the official Linux tarball request ended in EOF at the release redirect. As in [Phase 1](AUDIT.md#toolchain-and-flag-decisions), the compiler, `ez80-link`, fasmg and unused autotester came from a [pinned SDK mirror](https://github.com/Mortort/CEdev/tree/2ff86f9806e3fd1cb2d376a2d79a683ffb68f867). The compiler SHA-256 was `48be1659420d93b7acd92a6b2b9db731029a149b89be164ba1908f4115b43415`. The locally rebuilt v13 SDK headers, runtime, library stubs and metadata matched the mirror. Both installations share a compiler; they are not independent toolchains. Use the [official archive and digest](BUILD.md#install-cedev-on-debian-linux) for installation. The four AppVars matched a fresh [v15.0 library build](https://github.com/CE-Programming/toolchain/tree/v15.0) byte for byte.

| Build, 30 updates/s | Linked image | Transfer file | Writable `.data` + `.bss` |
| --- | ---: | ---: | ---: |
| 1.1 release | 36,097 B | 19,548 B | 340 B |
| 2.1 release | 38,058 B | 20,604 B | 360 B |
| **3.1 release, per-file `-Oz`, ZX0** | **39,143 B** | **21,312 B** | **360 B** |
| 3.1 `-Oz`, `LTO=YES` | 39,368 B | 21,407 B | 360 B |
| 3.1 `-Os`, no LTO | 40,297 B | 21,543 B | 360 B |
| 3.1 `-O2`, no LTO | 48,503 B | 22,977 B | 360 B |
| 3.1 `-Oz`, `PREFER_OS_CRT=YES` | 38,831 B | 21,034 B | 360 B |
| 3.1 debug, uncompressed | 40,073 B | 40,149 B | 360 B |
| **3.2 release, `-Oz` + no sibling calls, ZX0** | **41,653 B** | **23,110 B** | **360 B** |
| 3.2 `-Oz`, `LTO=YES` | 41,842 B | 23,156 B | 360 B |
| 3.2 `-Os`, no LTO | 42,890 B | 23,373 B | 360 B |
| 3.2 `-O2`, no LTO | 50,783 B | 24,758 B | 360 B |
| 3.2 debug, uncompressed | 42,849 B | 42,925 B | 360 B |
| **4.2 release, `-Oz` + no sibling calls, ZX0** | **44,394 B** | **23,808 B** | **363 B** |
| 4.2 debug, uncompressed | 44,394 B | 45,666 B | 363 B |
| **5.2 release, `-Oz` + no sibling calls, ZX0** | **46,088 B** | **24,684 B** | **363 B** |
| 5.2 debug, uncompressed | 47,280 B | 47,356 B | 363 B |

The release grew by **708 transfer bytes** over 2.1, with no static RAM increase. **3.2 grew the release by 1,798 transfer bytes over 3.1** (21,312 → 23,110), and **4.2 grew it by 698 transfer bytes over 3.2** (23,110 → 23,808) for the seven directional hero sprites, the facing/animation logic and the version tag; **5.2 grew it by 876 transfer bytes over 4.2** (23,808 → 24,684) for the six-row pause menu, the `ATLAS` scene and its static node table, still with no static RAM increase; its LTO, `-Os` and `-O2` variants were re-measured and rejected the same way (details in [GRAPHICS.md](GRAPHICS.md)). LTO, `-Os` and `-O2` grew the file without improving the paced panel rate. OS arithmetic saved 278 transfer bytes but moved 16 helpers to ROM without a target-ROM speed comparison. Keep arithmetic in RAM. `-ffunction-sections -fdata-sections` compiled but failed in v13's fasmg linker (`invalid argument` on `.text._draw_battle`). The stock linker dropped an unused probe function emitted in assembly and left identical bytes. Both standard builds use strict C11 warnings as errors, `HAS_LIBCXX = NO` and `HAS_PRINTF = NO`. Neither frame loop formats strings. The debug map alone contains the SDK [assertion failure handler](https://github.com/CE-Programming/toolchain/blob/v13.0/src/libc/assert.c) and its ROM `sprintf` reference (`0000BC`); neither is in the release.

- **Static data:** release `.text` 29,683 B (4.2: 28,164 B), `.rodata` 15,722 B (4.2: 15,551 B — +14 B node table, short labels, map strings), `.data` 0 B. Other image sections include the icon, startup and library table. `.bss` spans `D052C6` to `D05431` exclusive. Native size probes and symbols account for all **363 B** (unchanged in 5.2 — the map adds only `static const` data): `Timing` 20, lifecycle guard 1, `Game` 325 (the +2 is the transient `facing`/`walk` pair), field 4, rendering 12, and the new 1-byte diagonal phase (`stride`). The 290-byte walking patch and 114-byte battle share storage. No heap allocation, recursion or additional full-screen buffer in game code.
- **Stack:** `Input` lives in `engine_run`'s stack frame. `.su` reported 7 B for `engine_run`, 3 B for `input_scan`, 5 B for `game_step`, 20 B for `render`, 15 B for `timing_finish`, 29 B for the new `draw_atlas` and at most 52 B for a single function (`save_write`). Sampled ordinary stack depth reached 197 B on routes and 224 B during repeated saves. These are not worst-case bounds and exclude real OS call stacks and temporary GraphX stack-pointer use in VRAM.
- **Execution block:** with v15 libraries, simulated `asm_prgm_size` went from 39,293 B after decompression to **52,018 B** at `main`: 2,306 B FileIOC and 10,419 B GraphX relocated. KeypadC and LibLoad stayed in the synthetic archive. With v13 libraries the block was 52,394 B. This already includes code and read-only tables.
- **Separate storage:** two existing 76,800-byte LCD pages; four `.8xv` files totalling 15,511 transfer bytes; up to two 18-byte save records plus OS overhead. Do not add these numbers as if they were one RAM allocation. The stored program, execution block, work areas, VAT, stack and archive have different lifetimes. **60 KB free RAM after transfer** is a precaution, not a measured minimum. Remaining user RAM, flash costs, OS overhead and battery use are unknown.

## Regression pass

**Linux.** `make test` passed 25 groups under AddressSanitizer and UndefinedBehaviorSanitizer without CEdev (the original 21 plus `movement()`, `faces()` and, this phase, `atlas()` and `atlas_view()`). [Engine tests](../tests/test_engine.c) use deterministic clock, keypad and render doubles to check the real loop, 512 key combinations and 262,144 ordered transitions, launch holds, pause, dirty draws, all integer rates 20–30, rollover, stalls, invalid data and cleanup. Other groups cover the existing seven patterns, four endings and checkpoint failures, the complete four-direction facing and walk-cycle rules (including the controlled-diagonal pacing proof and door facing), and a software-page renderer suite checks damage tracking, NoClip bounds, the palette, all 25 in-image sprites (18 original plus the seven directional hero frames), both arena actor sprites and 2,239 cold paints against incremental draws (the 14 new ones from the six-row pause menu and map screens). GCC `-fanalyzer` passed on host logic. These tests do not execute the CE rasterizer.

**Faults fixed.** Injected menu rows could reach item arrays or select a destructive action. A saved scene ID alone did not guarantee a valid text page or encounter. Further checks after feature freeze exposed an out-of-range shift, table indices and an invalid second row on plain text. The new guards reject these before dispatch. A zero-interval timer no longer succeeds. The host regressions and a separate 26-case native fault sweep now exit without a fault-frame draw, wait or save. Normal return and failure are distinguishable.

**Build and package.** No project warnings. Earlier upstream builds emitted warnings in SoftFloat/math, convfont, the host LTO wrapper and CEmu. Rejected bad rates (0, 31, 25.25), missing icon, missing KeypadC stub and absent or directory-valued ROM paths. Checked parallel goals, missing dependency/side files, `30 → 25 → 30` and a no-change build. The [verifier](../tools/verify.py) checks the container, checksum, loader and decoded bytes, not execution. Negative checks rejected modified headers, all 152 individual loader-byte mutations, 74 damaged stream samples, swapped builds, missing package inputs, a wrong library and stale versions.

The [player ZIP](../release/SoulFallCE-5.2.zip) is **143,808 B** (57 files: the release, four libraries, SHA256SUMS, INSTALL, the [map](MAP.md) and [movement](MOVEMENT.md) reports, licenses and 41 build and test inputs). All transfer hashes passed on extraction, and a clean rebuild from the ZIP's `source/` with the v13 installation reproduced the 24,684-byte release byte for byte. (The [4.2 ZIP](../release/SoulFallCE-4.2.zip) was 134,136 B with the same structure.)

### Instrumented CEmu core, not TI-OS

A temporary runner used [this CEmu core revision](https://github.com/CE-Programming/CEmu/tree/5b829bf73b02b517ecc93309763161d1d3750969) at simulated 48 MHz, revision I, LCD DMA, synthetic archive and in-memory saves. It ran the actual eZ80 image, loader and libraries, replacing OS entry points. The runner checked the expanded image, 34 resolved targets and return to 16-bit LCD mode. It is not included in the game, Linux tests or ROM test.

- **Input and exit:** 19 [VRAM comparisons](../autotest.json) across two launches passed with v15 release/debug and v13 release. A separate pause run checked both pages, multiple held keys, releases, MODE edge behaviour, DEL, CLEAR and an unchanged counter during 60 idle steps. The [running](images/engine-test.png) and [paused](images/engine-paused.png) captures show frame 7 with different keys held. The 26 injected state failures each returned 1 and restored the LCD; normal exits returned 0. The 4.2 screenshot set refreshes the [title](images/title.png) (`SoulFallCE 4.2`), the [field](images/field.png) (the new south-idle hero), the [settings](images/options.png) and [credits](images/credits.png) pages, full room redraws ([Bellwood](images/bellwood.png), [Lamplow](images/lamplow.png)), a dialogue over an intact room ([Pip](images/pip.png)) and the engine panels; the [strike bar](images/clack.png) and [boss dodge](images/dodge.png) are unchanged battle screens.
- **Timing:** 60 idle title steps at 30 Hz used one keypad scan, zero draws and 1,912–1,914 clock calls per step. All 256 injected wrap offsets passed separately with v15 release/debug and v13 release. Adding 100,000 ticks produced a 1.755 ms step followed by a freshly paced 33.310 ms step. A stopped timer returned failure and restored the LCD after about 276 ms in the release test.
- **Preservation:** host route traces were byte-identical to 2.1. Replaying the keys on the native release matched the traced state for CHORUS (3,430 steps), SILENCE (3,901), ECHO (3,861) and NIGHT WATCH (3,782), excluding menu setup and exit. Debug also passed CHORUS. A 1.1 checkpoint restored `(8, 80)`; repeated saves, deduplication, damage fallback and repair passed.
- **Phase 4 movement (4.2 release and debug):** nine replays — CHORUS, ECHO, SILENCE, NIGHT WATCH, demo, survey, shifts, bruise and retry — matched the 3.2 reference's **live state on every sampled step with zero differences**. The only pixel differences were inside the player's 22×24 sprite box (the new directional frames) and the version text (217 pixels on the title, 460 across the suite); every other pixel matched. Three of the nine also passed on the debug build. The eleven-stage panel/pause/persistence sweep and the 36-case fault sweep passed on the 4.2 release, as did the full wraparound loop (0/256 failures) and the 30 Hz engine-test timing (33.333 / 33.365 ms). GCC `-fanalyzer` passed on both host builds.

- **Phase 5 world map (5.2 release and debug):** the four-ending route assertions and save-failure suites from 4.2 are preserved verbatim and pass unchanged; the new `atlas()` group proves open/close with byte-identical game state, six unique reciprocal connections, the full lock matrix against `world_exit_locked` (including half-cleared branch gates and both-end inspection) and keeper-light states, and `atlas_view()` proves the rendered pixels (current-room gold, mint/peach lines before and after clearing gates, light colours, objective line, one-cold-screen budget and cold-replay equality through `compare()`). Native CEmu runs could **not** be repeated this phase: the runner needs a TI-OS ROM, no permitted source provides one, and the CEmu GUI needs Qt packages unavailable in this environment. `autotest.json` was therefore extended (map and mapBack stages, six-row pause) with **placeholder CRCs** marked for recapture; the four affected entries are `paused`, `saveRow`, `map` and `mapBack`. GCC `-fanalyzer` passed on both host builds again.

| v15 release sample | Steps | Mean / max render time | Mean / max whole step incl. pacing |
| --- | ---: | ---: | ---: |
| Engine test, 20 Hz | 60 | 1.395 / 3.261 ms | 50.000 / 50.032 ms |
| Engine test, 25 Hz | 75 | 1.437 / 3.416 ms | 40.000 / 40.022 ms |
| Engine test, 30 Hz | 90 | 1.411 / 3.264 ms | 33.333 / 33.370 ms |
| Paused test, idle, 30 Hz | 60 | 0 / 0 ms | 33.334 / 33.365 ms |
| CHORUS walking, 30 Hz | 2,140 | 2.851 / 17.079 ms | 33.333 / 33.372 ms |
| CHORUS dodge, 30 Hz | 937 | 3.370 / 4.309 ms | 33.333 / 33.370 ms |
| CHORUS full field, 30 Hz | 42 | 65.713 / 78.048 ms | 67.175 / 79.444 ms |
| Engine test, 30 Hz (4.2 release) | 90 | 1.313 / 3.331 ms | 33.333 / 33.371 ms |
| Field walking, 4.2, warm | 89–99 | 0.318 / 3.465 ms | 1.036–1.040 / 13.486 ms |
| Field walking, 3.2, warm | 93–100 | 0.293 / 3.470 ms | 1.034–1.040 / 13.486 ms |

Measurements run from one keypad scan to the next. The render column includes return to the loop and entry to the first timing sample. **Full transitions can miss the target.** No calculator ROM was provided. The [own-ROM test](BUILD.md#cemu-with-your-own-rom), physical keypad, launch and relaunch under TI-OS 5.3.6.0022, USB transfer, real VAT/flash behaviour and physical timing remain unverified.

| Standard artifact | SHA-256 |
| --- | --- |
| `bin/SOULFALLCE.8xp` (4.2 release) | `775671726dbf087bd4495222a86301d173a1d885052915bd6bc53aafb9e53425` |
| `bin/debug/SOULFALLCE.8xp` (4.2 debug) | `b93c0d504a30e5159d0b4f15553c9be8818473a1ce8fb1164b5cec32e42a2f82` |
| `release/SoulFallCE-4.2.zip` | `549547a8cb32b487a2fbc703cd5af8b676aada3faea2d3547951c9aacac66447` |
| `bin/SOULFALLCE.8xp` (5.2 release) | `913bef361ed40630453e1a86290698ca4d185f5bbbd4094b584f73d1dbfc5f43` |
| `bin/debug/SOULFALLCE.8xp` (5.2 debug) | `fcdfe039e1851f188d02ae6def4bc15599ef93e9255475aeef9f757953f74619` |
| `release/SoulFallCE-5.2.zip` | `65fc528c63975c333c21e199fcfefef4922d8c7425c2a3d9a9a821c0eeeca2fe` |

## Repository metadata

The requested description is the first paragraph of the [README](../README.md). GitHub rejected the About edit with HTTP 403 (`Resource not accessible by integration`); the subsequent repository API read returned `description: null`. An administrator can paste the paragraph into **About → Edit** or grant the integration repository administration write permission. The name remains SoulFallCE.
