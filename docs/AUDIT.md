# SoulFallCE 1.1 — Phase 1 audit

> Historical record for the [1.1 source and program](../release/SoulFallCE-1.1.zip). In 2.1 the transfer file name and test targets changed. See the [current build guide](BUILD.md) and [Phase 2 report](ENGINE.md).

**Scope:** preserve the existing TI-84 Plus CE game, fix reproducible faults, and verify the development and transfer path. This is a 0.1 bug-fix increment from **1.0**, not a new gameplay release. The target remains TI-OS **5.3.6.0022**. See [BUILD.md](BUILD.md) for commands.

## Inventory and baseline

The supplied working tree contained a playable game, not a blank template. Only the README was tracked in the restored base; the other project files were present on disk. The 45-file input was preserved before edits. The archived build inputs matched the supplied source, the transfer checksums passed and a clean v13.0 build reproduced the [1.0 program](../release/SoulFallCE-1.0.zip) byte for byte. No new maps, story, encounters, inventory or save system were needed.

| Location | Audited responsibility |
| --- | --- |
| `src/main.c`, `game.*` | KeypadC scan, 30 Hz target, scene and pause transitions, shared game state |
| `src/world.*`, `field.c`, `dialogue.*` | Seven rooms, solid stamps, doors, interaction, items, puzzle, text and ending choices |
| `src/battle.*`, `enemies.c`, `soul.*`, `arena.c` | Five keepers, commands, trust, timing, retry and seven attack patterns |
| `src/render.*`, `ui.*`, `art.*`, `icon.png` | GraphX page swaps, changed regions, menus, font use, palette, 18 in-image 16×16 sprites, two smaller combat sprites and the separate shell icon |
| `src/save.*` | Two alternating AppVars, format 1, CRC-16 and validation of position, inventory and progress |
| `Makefile`, `tests/`, `autotest.json`, `tools/` | Native builds, host tests with fake FileIOC, CEmu checks, verification and packaging |
| `README.md`, `docs/`, `licenses/`, `release/`, `.gitignore` | Install/build notes, six captures, third-party terms, historical ZIP and exclusions for outputs and private dumps |

There are 13 game C files and 9 game headers. No unused game subsystem or duplicate asset set was found. The icon is for program metadata, not a runtime file dependency. The ZIP necessarily includes a copy of the buildable source. The two save copies are deliberate recovery storage. Options last for one session; saving remains manual and field-only.

## Problems found and repairs

- Without `cedev-config`, both `make` and `make clean` stopped at the old `Makefile:28`. `clean` and the host tests now have no SDK dependency. Native builds fail explicitly if the CEdev v13 layout is missing.
- CEdev reads the whole goal list. `make all debug` could produce just one uncompressed output with release definitions; `make test` skipped header dependencies. The outer Makefile now invokes [the CE configuration](../tools/ce.mk) separately for each variant, sequences parallel clean before compilation and builds a real release before invoking the autotester. No SDK files are patched.
- Changed flags could reuse stale objects, a removed header could strand a `.d` file, and an absent icon could silently become description-only metadata. Native builds now track configuration, generate `-MP` dependencies, require the icon and the three actual link stubs, and regenerate missing linker side files. Losing a `.d` file while retaining the corresponding assembly also led to a missed header change. The affected unit now recompiles automatically. The two variants use separate object and output trees.
- A failed FileIOC size query (`uint16_t` result `0xffff`) could be treated as proof that the newer save was corrupt. The new fault test reproduced an unsafe overwrite. Reads may fall back, but writes now stop on that error, including when the other slot is readable. Changed saves no longer encode and checksum twice. Save names and all 18 bytes of the record layout are unchanged.
- Revealing two characters at a time wrapped from 254 to 0 on a 255-byte page. A longer unsplit string could also loop in the length scan. The new boundary test failed on 1.0. The scan and reveal now stop at the byte limit, retain the next character and guard the unclipped text pen. Existing authored pages fit three lines (longest 99 bytes; widest line 232 px with both tested GraphX versions); this was a latent fault, not a claim that the shipped script hung.
- Native C11 checks enforce the 24-bit ABI, display size, arrow mapping, sprite header and shared buffer budget. Development assertions check rectangle and sprite bounds. Two small sprites no longer store trailing NUL bytes. The title now spells out SoulFallCE. `VERSION` drives the C title/credits, shell description and transfer comment. Both title CRCs and the title capture were measured again; the other five screen CRCs stayed unchanged.
- Packaging previously checked only the TI envelope. Both builds and packaging now check the version and compare the program payload with the linker image. A final negative test found that a damaged loader with a recalculated checksum could still pass the stream check. The verifier now checks the 152-byte v13 loader, including its patched addresses and sizes, against convbin as well. The ZIP includes the new build inputs and still excludes ROMs, saves, SDK binaries and intermediates.

## Toolchain and flag decisions

Debian 12 x86-64, GNU Make 4.3, GCC 12.2.0 for host tests and Python 3.11.2 for verification. The native build used [CEdev v13.0](https://github.com/CE-Programming/toolchain/tree/v13.0), `ez80-clang` / LLVM 15.0.7 ([compiler revision](https://github.com/CE-Programming/llvm-project/commit/db91fd729cd188daf925aaf5043a6ca0d3660655)), target `ez80`, fasmg `g.ktge`, `convimg` `f42fcf83` and [convbin `a94dd4c3`](https://github.com/mateoconlechuga/convbin/tree/a94dd4c30291b9762033431833cc8a1f3cef8227). The SDK supplies `-nostdinc`, its own system headers, startup, clock, linker script and library stubs. `ez80-link` is used for the optional bitcode experiment, not the normal fasmg link.

**Provenance limitation:** the official v13.0 release asset download ended in EOF at the GitHub release redirect. The fallback compiler, `ez80-link`, fasmg and unused autotester binaries came from a [pinned mirror](https://github.com/Mortort/CEdev/tree/2ff86f9806e3fd1cb2d376a2d79a683ffb68f867), not an independently authenticated official archive. The v13 headers, runtime, stubs, metadata and conversion tools were rebuilt from the tagged upstream sources and pinned submodules. `include/`, `lib/` and `meta/` matched the fallback installation byte for byte. Both installations share a compiler and reproduced the same 1.0 release. The `ez80-clang` binary used here has SHA-256 `48be1659420d93b7acd92a6b2b9db731029a149b89be164ba1908f4115b43415`. The four bundled v15.0 AppVars matched a fresh [v15.0 source](https://github.com/CE-Programming/toolchain/tree/v15.0) build. Use the **official** release and checksum in [BUILD.md](BUILD.md) for local installs.

| 1.1 experiment, ZX0 | Linked `.bin` (B) | `.8xp` (B) |
| --- | ---: | ---: |
| **`-Oz`, per translation unit, RAM arithmetic helpers** | **36,097** | **19,548** |
| `-Oz`, LTO | 36,217 | 19,607 |
| `-Os`, no LTO | 37,203 | 19,785 |
| `-Oz`, `PREFER_OS_CRT=YES` | 35,782 | 19,292 |

The last option saved 256 transfer bytes but moved arithmetic helpers to additional OS entry points. It was not selected without a target ROM or hardware comparison. The normal build keeps `PREFER_OS_CRT=NO`, `PREFER_OS_LIBC=YES` and disables unused C++ and printf support. No floating-point or heap routines are needed by the game.

`-ffunction-sections -fdata-sections` and `-fdata-sections` alone compiled but failed at the fasmg link (`invalid argument` on `.text._draw_battle` / `.rodata._.str`). They are not enabled. An unreferenced test function was emitted in assembly but dropped by the stock linker, leaving an identical `.bin`; no GNU `--gc-sections` flag is passed. The optional final LLVM pass rejected `-MP` as unused under `-Werror`; it is now limited to dependency-generating compilations. `-fstack-usage` emitted `.su` files without changing the image (12 per build; `enemies.c` is data only).

The original flags produced no game warnings. Enabling conversion checks exposed 11 signed/unsigned conversions in drawing, collision extents and orbit coordinates. They were reviewed and made explicit. Both native builds pass `-Wall -Wextra -Wshadow -Wconversion -Wdouble-promotion -Wstrict-prototypes -Wmissing-prototypes -Wformat=2 -Wundef -Werror`. Separate **upstream source builds** produced warnings in soft-float/math, convfont, the host LTO wrapper and the CEmu core; these were not game warnings and no upstream source was edited to silence them.

## Actual size and RAM evidence

| Measurement | 1.0 baseline | 1.1 |
| --- | ---: | ---: |
| Release `.8xp`, including container | 19,486 B | 19,548 B |
| Release linker image | 36,075 B | 36,097 B |
| `.text` / `.rodata` / `.data` | 23,236 / 12,172 / 0 B | 23,244 / 12,186 / 0 B |
| `.bss` | 340 B | 340 B |
| Debug `.8xp`, uncompressed | 36,151 B | 36,951 B |

Debug includes assertions, so its 36,875-byte linker image differs from release. The [player ZIP](../release/SoulFallCE-1.1.zip) is 95,475 bytes; transfer the five calculator files inside it, not the ZIP itself.

| 1.1 output | SHA-256 |
| --- | --- |
| `bin/SOULFALL.8xp` | `9cb6a767e43e39d4813cf0c19d7abef338c59339200bd2ea005cf7e70289c2ca` |
| `bin/debug/SOULFALL.8xp` | `434968496a9bc3ff0948a68f0ce5af19676ed7d755fe6eacc3881b0634b87dec` |
| `release/SoulFallCE-1.1.zip` | `a6f8158b738e772e3f24495ceb7cb431d1434773ad366d5df5dcd34aedc08df8` |

- The release map places `.bss` at `D052C6` to `D0541A` (exclusive). Native `sizeof` probes and symbols account for 324 B of `Game`, 4 B of field state and 12 B of render state. The 290 B walking patch (header + 16×18 pixels) and 114 B `Battle` overlap. The latter contains 24 four-byte shots, **21** live at peak in the route tests. These are not additional allocations.
- Largest individual compiler frame: **52 B** (`save_write`). The ordinary stack moved at most **210 B** below its initial top during the sampled simulated runs including repeated saves. This is an observed high-water mark, not a bound including real OS calls or GraphX's temporary use of the stack pointer for VRAM operations.
- The four v15.0 `.8xv` files total **15,511 B** including transfer headers, not a measurement of flash consumption. The simulated `asm_prgm_size` was **36,247 B** after ZX0 expansion, then **48,972 B** at `main` with 10,419 B of GraphX and 2,306 B of FileIOC relocated. KeypadC and LibLoad stayed in the simulated archive. With v13.0 libraries the corresponding block was 49,348 B.
- The two 320×240 8-bit GraphX pages use existing LCD memory, **76,800 B each**. No second full frame is allocated in user RAM. Walking synchronises 20×22 pixels plus changed prompts. Static scenes avoid idle redraws; combat reuses the portrait when switching commands.
- **Do not add these numbers to estimate an OS minimum.** The stored program, execution block, fixed work areas, stack, VRAM, VAT and OS buffers have different roles. Allow about **60 KB free user RAM after transfer** as a precaution, not a measured minimum. Saves need up to two 18-byte payloads plus OS overhead. Real free RAM, flash overhead and minimum headroom are unmeasured.

## Regression and timing evidence

1. Clean builds and mixed parallel goals produced the same two native files. Extracting the player ZIP, checking all five transfer hashes, running host tests and rebuilding from `source/` produced byte-identical release and debug programs. An offline repack also matched. SDK-free `clean` and `check`, changed headers and flags, and missing side files were tested. Negative checks rejected missing inputs, stale installation versions, wrong libraries, malformed TI fields, checksum damage, modifications at each loader byte and corrupt/truncated ZX0 data. The native format is an unarchived type `06` variable named `SOULFALL` starting `EF 7B 00`.
2. GCC static analysis of the portable game logic was clean. All eight ASan/UBSan test groups passed, including failed size lookup, interrupted saves, repair, serial wrap, worst-case text counters, doors, control transitions, seven no-hit patterns and four complete routes.
3. A temporary instrumented [CEmu core](https://github.com/CE-Programming/CEmu/tree/5b829bf73b02b517ecc93309763161d1d3750969) ran the real eZ80 bytes, ZX0 stub, LibLoad, GraphX, KeypadC and FileIOC with LCD DMA, a synthetic archive, in-memory variables and **simulated OS entry points**. The expanded bytes matched the linker image and all 34 library targets resolved. Replaying the host routes as keypad inputs matched state and outcomes for CHORUS, SILENCE, ECHO and NIGHT WATCH. Debug completed the peaceful route. The nine VRAM comparisons in `autotest.json` matched in a separate keypad replay with a fresh process for relaunch (release with v13 and v15 libraries, debug with v15). A 1.0 checkpoint restored `(8, 80)` in 1.1. Repeated saves, damaged-copy fallback and repair were also exercised.
4. At a simulated 48 MHz (revision I), peaceful-route **render only** mean/max: 2,140 walking updates **3.335/17.251 ms**, 937 active dodge updates **3.308/4.164 ms**. Full field redraws averaged **65.421 ms**. The loop targets 30 updates/s without catch-up bursts. These are not hardware FPS or guaranteed deadlines.

The temporary harness is not part of `make check` or `make test`. There was no calculator ROM, so `make test` stopped at the documented `AUTOTESTER_ROM` prerequisite. **Real OS launch/relaunch, VAT/flash behaviour, USB transfer and physical device timing remain untested.**

## Repository metadata

The requested description is the first paragraph of the [README](../README.md). During this audit, the GitHub integration rejected the About edit with HTTP 403 (`Resource not accessible by integration`); reading the description again returned an empty string. A repository administrator can paste the paragraph into **About → Edit** or grant the integration repository administration write access. No rename is needed.

## Working conventions

Use C11, short single-purpose functions and `static` for private data/functions. Keep authored tables `const`, sizes explicit, and graphics in the existing page/patch scheme. On this ABI `int` and pointers are 24-bit, `long` and `clock_t` are 32-bit. Use signed intermediates for differences, check bounds before narrowing, and encode save bytes explicitly rather than serialising a struct. Keep input, logic and drawing separate. Avoid variable-sized stack arrays, recursion, floating point and per-frame allocation. Check the map, `.su` files and tests after changes; audit bounds before using GraphX `NoClip` calls.
