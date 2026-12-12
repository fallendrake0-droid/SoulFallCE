# SoulFallCE 2.1 — Phase 2 runtime and measurements

**Target:** TI-84 Plus CE, eZ80, TI-OS 5.3.6.0022, 320×240 colour LCD and physical keypad. [Build and test on Debian](BUILD.md) · [Controls](../README.md#play) · [Engine test](../README.md#engine-test)

## Baseline and scope

The fetched `main` at `32bc39c` had only a README. The supplied working tree also contained the [Phase 1 project](AUDIT.md), including a playable Tide Bell adventure. The 1.1 ZIP checksum, enclosed build inputs and five transfer checksums matched. All eight original Linux groups passed. Clean native builds reproduced both recorded 1.1 hashes; the 19,548-byte release was identical to the ZIP's program. That tree was preserved before changing the loop.

This phase adds runtime features, so [VERSION](../VERSION) goes from 1.1 to **2.1** (+1). The existing adventure and save format stay in place. The changes do not add a map, encounter, graphics engine or save system.

## One frame, one owner

[main.c](../src/main.c) checks the build's ABI and target rate and pairs a successful `engine_init` with `engine_shutdown`, even if `engine_run` fails. [engine.c](../src/engine.c) rejects double initialisation and running before init or after exit. Invalid timing configuration is rejected before taking over the LCD. GraphX's `gfx_Begin` and `gfx_End` return `void`; there is no success code to test. The active guard prevents a second `gfx_End`. Missing libraries or failures before `main` are handled outside this loop by the loader.

1. **Input.** [input.c](../src/input.c) calls `kb_Scan` once, reads groups 1 (2nd, DEL), 6 (ENTER, CLEAR) and 7 (arrows) once each and keeps eight independent bits. Only ENTER needs moving. XOR with the previous held mask identifies changes; intersect with the new or old mask for presses or releases. The launch sample starts held without a press. `OK` is a mask, not a ninth key: two simultaneous confirms give one action. Movement uses held keys; menus use edges. No repeat timers or release waits.
2. **Update.** [game.c](../src/game.c) owns one byte of scene identity, not a parallel engine/game state machine. `BOOT` checks for an existing checkpoint and enters `TITLE`. **Engine test** enters `TEST`; DEL restores its title row and CLEAR requests `EXIT`. Existing field, dialogue, battle and menu handlers are dispatched once, not recursively. `screen` clears the old row and notice and requests a full entry draw. Pause preserves the interrupted scene and row and validates them on resume. Unknown IDs fail closed, never as combat. On `EXIT` there is no final draw or delay.
3. **Render.** [render.c](../src/render.c) skips idle scenes and dispatches only drawable states. Normal scene changes use GraphX swaps and the existing synchronisation rules. `TEST` draws the static panel once, then blits a **64×8** counter and only changed **42×22** keys. `gfx_PrintUInt` handles the CE's full eight-digit unsigned range. No formatting buffers. The debug-only previous-delta display and drawing assertions are absent from release.
4. **Timing.** [timing.c](../src/timing.c) records the completed frame, delta and elapsed ticks after rendering, including any wait. A late step finishes immediately and starts a fresh budget at the observed time. There is no catch-up queue or skipped game update. The frame counter wraps modulo 2²⁴ on CE; the clock and accumulated elapsed ticks wrap modulo 2³² (about 36.4 hours). Subtraction is unsigned; an individual interval must be shorter than one whole clock wrap.

## Why 30 updates/s?

Before choosing the rate, the 1.1 image was exercised in the core simulation described below. Its 133 short beach walking redraws averaged 0.732 ms; a full beach redraw took 60.822 ms. [Earlier full-route measurements](AUDIT.md#regression-and-timing-evidence) also showed that normal walking and dodging fit 33.3 ms, while room changes can exceed even 50 ms. Keeping **30** preserves the existing frame-based gameplay speed. `make FPS=20` through `make FPS=30` select an integer target; lower values slow movement, text and combat too.

The v13 [CRT](https://github.com/CE-Programming/toolchain/blob/v13.0/src/crt/crt0.src) configures timer 1 to count up at 32,768 Hz without an overflow interrupt. [`clock()`](https://github.com/CE-Programming/toolchain/blob/v13.0/src/libc/clock.src) reads it through the SDK's [two-sample routine](https://github.com/CE-Programming/toolchain/blob/v13.0/src/ce/atomic_load_increasing_32.src). No new interrupt handler, timer reservation or CPU speed change. The quotient and remainder are calculated at startup. At 30 Hz, 22 frames of 1,092 ticks plus eight of 1,093 total exactly 32,768 ideal ticks. Actual overruns are not hidden.

This is a **bounded active wait**, not a power-saving sleep. The CRT disables interrupts, so the game doesn't assume `halt` will wake it. [CEdev's sleep helper](https://github.com/CE-Programming/toolchain/blob/v13.0/src/ce/sleep_common.src) also polls and compares an absolute deadline. Instead, only the timing stage polls elapsed ticks. At 48 MHz even a 50 ms budget is 2.4 million cycles; v13's `clock()` alone costs at least 281 cycles under the SDK's RAM timing assumptions. The 16,384-iteration limit leaves margin and returns an error if the timer stops. A 60-step idle-title run at 30 Hz with v15 libraries took 1,725–1,727 clock calls per step, **one** keypad scan and **zero** redraws per step. KeypadC and GraphX still depend on functioning hardware.

## Native build and memory

Debian 12 x86-64, GNU Make 4.3, Python 3.11.2, GCC 12.2 for Linux tests. Target: [CEdev v13.0](https://github.com/CE-Programming/toolchain/tree/v13.0), `ez80-clang` 15.0.7, fasmg `g.ktge`, `convimg` `f42fcf83`, `convbin` `a94dd4c3`. The [build configuration](../tools/ce.mk) uses the SDK include path, CRT, linker script and only the FileIOC, GraphX and KeypadC stubs. A `convbin -n SOULFALLCE` probe failed with the eight-character limit. The SDK's independent `TARGET8XP` creates `SOULFALLCE.8xp` directly while keeping the protected TI variable `SOULFALL` in RAM (type `06`, marker `EF 7B 00`).

**Provenance limit:** the official Linux tarball request ended in EOF at the release redirect. As in [Phase 1](AUDIT.md#toolchain-and-flag-decisions), the eZ80 compiler, `ez80-link`, fasmg and unused autotester came from a [pinned SDK mirror](https://github.com/Mortort/CEdev/tree/2ff86f9806e3fd1cb2d376a2d79a683ffb68f867). The compiler SHA-256 was `48be1659420d93b7acd92a6b2b9db731029a149b89be164ba1908f4115b43415`. The v13 SDK sources and pinned submodules were rebuilt locally; headers, runtime, stubs and metadata matched the mirror. Both installations share a compiler, not two independent toolchains. Use the [official archive and digest](BUILD.md#install-cedev-on-debian-linux) for installation. The four bundled AppVars matched a fresh [v15.0 library build](https://github.com/CE-Programming/toolchain/tree/v15.0) byte for byte.

| Build, 30 updates/s | Linked image | Transfer file | Writable `.data` + `.bss` |
| --- | ---: | ---: | ---: |
| 1.1 release | 36,097 B | 19,548 B | 340 B |
| **2.1 release, per-file `-Oz`, ZX0** | **38,058 B** | **20,604 B** | **360 B** |
| `-Oz`, `LTO=YES` | 38,250 B | 20,693 B | 360 B |
| `-Os`, no LTO | 39,258 B | 20,907 B | 360 B |
| `-Oz`, `PREFER_OS_CRT=YES` | 37,746 B | 20,332 B | 360 B |
| 2.1 debug, uncompressed | 38,930 B | 39,006 B | 360 B |

LTO and `-Os` both grew the file. Using OS arithmetic saved 272 transfer bytes but moved 16 helpers into ROM without a target-ROM speed comparison; retain RAM arithmetic. `-ffunction-sections -fdata-sections` compiled but failed in v13's fasmg linker (`invalid argument` on `.text._draw_battle`). The stock linker dropped an unused probe function despite it being emitted in assembly, leaving identical image bytes. No unsupported GNU linker switches or warning suppressions. Both standard builds use strict C11 warnings as errors and no C++ or printf support.

- **Sections:** release `.text` 24,901 B, `.rodata` 12,490 B, `.data` 0 B. The rest of the linked image includes the icon, startup and library table. The map's `.bss` spans `D052C6` to `D0542E` exclusive. Native size probes and symbols account for all **360 B**: `Timing` 20, lifecycle guard 1, `Game` 323, field 4, rendering 12. A three-byte `Input` lives in `engine_run`'s stack frame. `Game` still overlays the 290-byte walking patch with the 114-byte battle. No heap allocation, recursion, floating point or extra full-screen buffer in game code.
- **Stack:** `.su` reported 6 B for `engine_run`, 15 B for `timing_finish` and at most 52 B for any one function (`save_write`). Sampled ordinary stack depth in the simulation reached 192 B on routes and 219 B during repeated saves. Not a worst-case bound; real OS call stacks and temporary GraphX stack-pointer use in VRAM are not included.
- **Execution block:** with v15 libraries, simulated `asm_prgm_size` went from 38,208 B after decompression to **50,933 B** at `main`: 2,306 B FileIOC and 10,419 B GraphX relocated. KeypadC and LibLoad stayed in the synthetic archive. With v13 libraries the block was 51,309 B. The execution block already includes the loaded code and read-only tables.
- **Separate storage:** two existing 76,800-byte LCD pages; four `.8xv` files totalling 15,511 transfer bytes; up to two 18-byte save records plus OS overhead. These are not directly additive. The compressed stored variable, execution block, system work areas, VAT, stack and archive have different lifetimes. **60 KB free RAM after transfer** is a precaution, not a measured minimum. Actual remaining user RAM, flash costs, OS overhead and battery usage are unknown.

## Regression pass

**Linux.** `make test` passed 12 groups under AddressSanitizer and UndefinedBehaviorSanitizer. [Engine tests](../tests/test_engine.c) use deterministic clock, keypad and render doubles. They check all 256 key masks, all 65,536 consecutive pairs, launch holds, transitions, the full loop, dirty rendering requests, invalid rates, all integer rates 20–30, counters, stalls and cleanup. The existing tests still cover the seven attack patterns, four endings and checkpoint failures. GCC `-fanalyzer` also passed on host logic. None of these tests draws to a real LCD.

**Native build.** No game warnings. Separate upstream builds reported warnings in SoftFloat/math, convfont, the host LTO wrapper and CEmu. The v15 source tar has no `.git` metadata; supplying `GIT_SHA=v15.0` fixed its `git describe` diagnostics. Tests rejected invalid `FPS=0` and `FPS=31`, a missing icon and a missing KeypadC stub. Clean parallel variants, the transfer-file goals, a missing `.d` plus a touched timing header, and a build without source changes were checked. The [verifier](../tools/verify.py) checks headers, checksums, loader fixups and decoded bytes, not execution.

**Package.** The [player ZIP](../release/SoulFallCE-2.1.zip) is 104,275 B (52 files, including 41 build and test inputs). All five transfer hashes passed. An offline repack matched, and rebuilding from `source/` with the second v13 installation reproduced both native images and transfer files byte for byte. Negative checks rejected altered TI headers and checksums, changes at each of the 152 loader bytes, damaged ZX0 streams, mismatched images, missing inputs, a wrong library and stale installation versions.

**Instrumented CEmu core, not TI-OS.** A temporary runner used [this core revision](https://github.com/CE-Programming/CEmu/tree/5b829bf73b02b517ecc93309763161d1d3750969) at simulated 48 MHz, revision I, LCD DMA, synthetic archive and in-memory saves. It ran the actual eZ80 image, loader and libraries, substituting OS entry points. It checked the expanded image, 34 resolved targets and return to 16-bit LCD mode. The runner is not in the game, host suite or ROM test.

- Replaying host routes as hardware key events matched game state and outcomes for CHORUS (3,430 steps), SILENCE (3,901), ECHO (3,861) and NIGHT WATCH (3,782), excluding menu setup and exit. Debug also passed CHORUS. A separate keypad replay checked the 14 [VRAM comparisons](../autotest.json), with a fresh process for relaunch. It exercised the key lights, saves, title return and Continue. A 1.1 checkpoint loaded at `(8, 80)`; repeated saves, damage fallback and repair also passed.
- **Rollover fix:** deliberately placing timer 1 just before `0xffffffff → 0` exposed a torn sample. v13 can choose a mixed `0x00ffffff` or `0x0000ffff` as the smaller of two reads. A 30 Hz step ended after 15.643 ms. Five of 256 injected offsets failed in a separate v13-library sweep. The runtime now confirms a wrap before accepting it; **0/256 failures** each with v13 and v15 libraries. There is no second read on ordinary frames. A stopped counter caused a bounded failure and LCD cleanup; a large delay did not cause catch-up.
- Other regressions exposed an invalid resume cursor that could reach the item array and simultaneous confirm/cancel discarding progress on **Go to title**. Invalid resume now exits safely, and cancel wins. Only changed test keys are blitted and seven keypad bits keep their native positions.

| v15 simulation sample | Steps | Mean / maximum render time | Mean whole step incl. pacing |
| --- | ---: | ---: | ---: |
| Engine test, 20 Hz | 60 | 1.440 / 3.330 ms | 50.000 ms |
| Engine test, 25 Hz | 75 | 1.433 / 3.406 ms | 40.000 ms |
| Engine test, 30 Hz | 90 | 1.472 / 3.405 ms | 33.333 ms |
| CHORUS walking, 30 Hz | 2,140 | 2.794 / 17.100 ms | 33.333 ms |
| CHORUS dodge, 30 Hz | 937 | 3.391 / 4.312 ms | 33.333 ms |
| CHORUS full field, 30 Hz | 42 | 65.340 / 71.727 ms | 66.781 ms |

Measurements are from the keypad scan to the next scan. The render column includes return to the loop and entry to the first timing sample. Some full transitions miss the target. **These are not hardware FPS.** No calculator ROM was provided. The [own-ROM test](BUILD.md#cemu-with-your-own-rom), physical keypad, launch and relaunch under TI-OS 5.3.6.0022, USB transfer, real VAT/flash operations and physical timing remain unverified.

| Standard artifact | SHA-256 |
| --- | --- |
| `bin/SOULFALLCE.8xp` | `e9196ef4564b12af7b04d31a48cc3ba28fc2582aea6c9af2e241541adf6181dc` |
| `bin/debug/SOULFALLCE.8xp` | `697d5643a09e855dc71daf7d10535b365227411482fa492a4ac917727927d73e` |
| `release/SoulFallCE-2.1.zip` | `681eda3ab2834095fe5e895404d02a4fa4e5b6729ee713cee0811321963473a8` |

## Repository metadata

The requested description is the first paragraph of the [README](../README.md). The GitHub integration rejected the About edit with HTTP 403 (`Resource not accessible by integration`); the final repository API read returned `description: null`. An administrator can paste the paragraph into **About → Edit** or allow repository administration writes. The repository name is unchanged.
