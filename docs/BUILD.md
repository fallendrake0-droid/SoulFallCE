# Building SoulFallCE 16.5

This builds a **native TI-84 Plus CE** program for **TI-OS 5.3.6.0022**, not an executable for the computer. To play without compiling, use the [player ZIP](../release/SoulFallCE-16.5.zip) and [transfer instructions](../README.md#install-on-a-ti-84-plus-ce). The [Phase 4 movement report](MOVEMENT.md), [Phase 3 renderer report](GRAPHICS.md) and [engine notes](ENGINE.md) record the build environment, tests and limits of the measurements.

## Install CEdev on Debian Linux

Tested on Debian 12 x86-64. On a Chromebook, enable the Linux development environment and run `uname -m` in Terminal. The Linux SDK here requires **`x86_64`**. On an ARM Chromebook use the prebuilt game or build on a supported machine. Use **Linux files**, not a non-executable shared mount, and paths without spaces. USB access for transfer is separate from building.

Install the host requirements (GNU Make, GCC for tests, Python 3 for verification and packaging, and the SDK's runtime libraries):

```sh
sudo apt update
sudo apt install build-essential ca-certificates curl git python3 unzip libtinfo6 libzstd1 zlib1g
```

Use the [official v13.0 Linux release](https://github.com/CE-Programming/toolchain/releases/tag/v13.0), not a source tarball or the moving `latest` link. **Use a fresh directory** so different CEdev releases do not mix. The following commands keep the SDK outside the game and leave your working directory unchanged:

```sh
(
  set -e
  mkdir -p "$HOME/ce-sdk-13"
  cd "$HOME/ce-sdk-13"
  curl -fL -o CEdev-Linux.tar.gz https://github.com/CE-Programming/toolchain/releases/download/v13.0/CEdev-Linux.tar.gz
  echo '21ecdfd9b8d9ffc9c2b45e0dc78ec4dc024e82d484cd245f6534941fdbcf397f  CEdev-Linux.tar.gz' | sha256sum -c -
  tar -xzf CEdev-Linux.tar.gz
)
```

Stop on any error. If the download is blocked, obtain the same release asset on a network that can follow GitHub's release redirects, copy it to Linux files and verify the same SHA-256 **before** extracting. **Phase 8 note:** on the release host the asset redirect was unreachable, so the 8.2 binaries were rebuilt from source instead — `CE-Programming/llvm-project` branch `z80-15.0.7` for `ez80-clang`/`ez80-link` (CI configure flags, `Target: ez80`, health-checked with `ez80-clang -S`) and `CE-Programming/toolchain` tag `v13.0` with every nested dependency pinned to its submodule SHA, installed with `make all && make install DESTDIR=/opt/`. The exact revisions are recorded in [ENGINE.md](ENGINE.md#native-build-and-memory); the resulting installation satisfies the same `cedev-config --version` = `v13.0` and `ez80-clang --version` = Clang 15.0.7 / `Target: ez80` checks below. Do not run the compiler as root. Repeat the `export` in each new terminal:

```sh
export PATH="$HOME/ce-sdk-13/CEdev/bin:$PATH"
cedev-config --version
cedev-config --prefix
cedev-config --makefile
ez80-clang --version
```

Expect `v13.0`, the corresponding `CEdev` root and `meta/makefile.mk`, and Clang 15.0.7 with `Target: ez80`. The [toolchain repository](https://github.com/CE-Programming/toolchain) and [documentation](https://ce-programming.github.io/toolchain/) also describe newer releases. This build uses the v13 fasmg pipeline, not the later ELF pipeline. The **v15.0 AppVars** in the ZIP are runtime libraries, not a compiler upgrade.

## Build from the checkout or player ZIP

Use the checkout containing `Makefile`, `VERSION`, `src/` and `tools/`. If you downloaded the ZIP instead, run the following from the directory containing it:

```sh
unzip SoulFallCE-16.5.zip -d SoulFallCE-16.5
(cd SoulFallCE-16.5 && sha256sum -c SHA256SUMS)
cd SoulFallCE-16.5/source
```

From either source root, run:

```sh
make version
make clean
make test
make
make debug
sha256sum bin/SOULFALLCE.8xp bin/debug/SOULFALLCE.8xp
```

| Command | Result |
| --- | --- |
| `make` / `make release` | `bin/SOULFALLCE.8xp`, ZX0 packed, ready to send to **RAM** |
| `make debug` | `bin/debug/SOULFALLCE.8xp`, uncompressed, with drawing assertions, a frame-tick readout in Engine test and a separate `.debug` file |
| `make FPS=25` | Rebuild release for 25 updates/s. Use an integer from 20 to 30; plain `make` defaults to 30. The game uses fixed steps, so changing the rate also changes speed. |
| `make -j2 all debug` | Both variants, with separate object directories |
| `make -B V=1` | Forced, verbose release rebuild showing compiler, include paths, assembly/link and conversion commands |
| `make clean` | Removes `obj/`, `bin/` (including any ZIP there) and `build/check`; preserves `build/libraries/` and `release/` |
| `make test` / `make check` | GCC host assertions with AddressSanitizer and UndefinedBehaviorSanitizer. No CEdev, calculator or ROM required. |
| `make test-rom` | Builds and verifies release first, then runs CEdev's CEmu autotester with your own ROM (below). This was the `test` target in 1.1. |

`clean` also works without CEdev. `make test` runs the runtime and game logic in `build/check`. Only the host compiler sees `tests/fakes/` (clock, KeypadC, FileIOC and GraphX) and the rendering hooks in `tests/test_engine.c`. The 100 groups cover lifecycle and failure paths, scan and draw counts, all pairs of nine-key snapshots, wraparound, pacing, test and adventure pause/resume, invalid cursors and scene data, menus, dialogue, movement, the full four-direction facing and walk-cycle suite, seven dodge patterns, all seven endings (including full REMEMBRANCE, DAYBREAK and TIDELIGHT playthroughs), damaged or interrupted saves, the progress-byte contract (`sizeof(Player)` 12, `progress` at offset 8, handcrafted 7.2 records, eight echo round-trips, reserved bit 7), the ending-archive integrity and recovery paths (both AppVars, CRC and sequence validation, ambiguous orderings, every I/O failure, the fifth, sixth and seventh bits, old four-, five- and six-bit records and id bounds), the Daybreak decision matrix (all five preconditions, Stay override, every charm and difficulty, NULL and purity), two full Daybreak routes (scripted and reverse-order Echoes) with an untouched Player and a live checkpoint, the seven-bit archive and failed-Daybreak-write retry, the six-row title and seven-row Endings gallery behaviour (row select and wrap, locked Daybreak and Tidelight, `Endings n/7` and `n/a`), the three fragments (six collection orders, once-only grants, the full final-choice table), the Field Journal route, its scene guards and pure progress helpers (all 16 cache combinations, every keeper state, byte-for-byte Player preservation, all eight echo combinations), the Phase 9 difficulty system (the three-state Tide selector with simultaneous-key rules, Standard/Gentle/Tempest power and the 30/45/20 guard windows with and without Shell, all seven patterns' velocities in all three modes, no-hit routes through every pattern per mode, and all six endings replayed in all three modes), the Phase 10 fourth charm (every unlock subset of `charm_unlocked` including all eight Echo combinations, the four-charm cycle with skipped unlocks and corrupt-value recovery, FIGHT +0/+2/+1 through the real strike, the exact charm-by-difficulty power table for all five enemies, handcrafted 1.0-9.2 charm records with Tideglass round-trip and rejection on read and write, and archive bytes untouched), the Phase 12 Glass Shoal (the eighth room's reciprocal Crown landing and shared Vesper gate from both sides, entry and return coordinates, walkable bounds, scenery bounds and objective; the full optional Morrow encounter — intro and portrait, the two ACT rows with trust progression, the wrong-action counter, the three-step peaceful route, FIGHT defeat, retreat, damage and healing, pause and resume, return to the Shoal, no reward farming and only Morrow's bit moving; handcrafted 11.2 records through the new validator with both new gates, every original room round-tripping and the spared-implies-cleared rule; the exhaustive story-ending matrix with Morrow unresolved, defeated and spared plus Daybreak's five conditions unchanged; the eight-node map with shut and open landing colours and Morrow's light; and the six-row journal with every keeper state), the Phase 13 Glass Song (the runtime bit contract beside the static asserts, `resonance_ready` over all eight Echo combinations with Morrow/charm/room/already-sung variants and purity, the real field sequence — wrong-order scatters, one-step advances, restart-at-Keel, fail-closed prerequisite messages, charm switching mid-sequence, Morrow unresolved/defeated/spared parity, the one-time grant — the exact +2 maximum and HP reward at three levels with capping and save round-trip, the transient counter across dialogue, pause/resume, a real Morrow retreat, room crossings, New Game, the title and Continue with the impossible-counter clamp, handcrafted 12.2 fixtures loading unchanged with the bit-7 gates in both directions, Morrow optional, charm and room never checked, the `0x7f` old mask excluding bit 7 and the archive slots untouched, plus the ending matrix replayed with resonance through the real final choice), the Phase 14 Tidelight ending (the seven-condition pure rule with the optional-pair matrix, a full route through Morrow's spare, the three stations, every cache and the bell with an untouched Player and a live checkpoint, the final-choice priority with all seven ids reachable, all four charms by all three difficulties by both optional parts, and the seven-bit archive with bit-6/bit-7 split, handcrafted old fixtures, id bounds, failed-write retry, wrap, backup and checkpoint independence), the Phase 15 audit fixes (each locked doorway naming its own keeper — Bell Crown's east landing included — via real field input, and sealed exits, unknown rooms, keeper-less rooms, the signless Crown board, non-cache chests and a stray Tide Bell all failing safe with no state change), the Phase 16 combat groups (spawn-fairness parks across all seven patterns in three modes, trust-rotated attack sequencing against the published keeper tables with turn wrap and resume safety, all six ACT orders with wrong-answer counters and Spare, the full FIGHT timing curve with charms in all three Tide modes, item and mercy edge cases with death and retreat stock semantics, corrupted-battle-state fail-closed checks, exact attack limits and volley ticks, and the battle-feedback and strike-alignment renderer groups), the Phase 17 world and story groups (the eight-room objective matrix, every state variant of every sign, all six keepers' spared and defeated follow-ups, the full Pip/Fen letter sequence with later reactions, contextual chest and Echo pages, dialogue page/line/width limits and continuation, the six room glints with delivery and room round-trips, the story-panel width and border checks, and read-only inspection), the Phase 18 save-reliability groups (the harness fault selftest, checkpoint and archive serial matrices, torn writes for both files, the four-slot open/read/size/close failure matrix with pair isolation, all 256 values of every Player field against pinned story rules, crash-between-operations restart recovery, the API and output-pointer contracts, checkpoint/archive independence, the title status truth and the passive save-status renderer), and — in `build/check-render` — renderer damage tracking, NoClip bounds, the original palette, all 26 in-image sprites (18 original plus the seven directional hero frames plus the glass shore-bird), both arena actor sprites, the gallery, archived-ending, journal and echoes views (glyph appearances, live vs archived REMEMBRANCE, DAYBREAK and TIDELIGHT, seven-row navigation) the Glass Shoal theme, water and surf, board, glass shore-bird portrait, six-light HUD dot, locked and open landing doors and byte-identical cold frames across enter, leave, save-load state and re-enter, the Glass Song stations dormant, lit and sung with the clue and requirement dialogs, the HP meter's new bar, the journal Quiet/Sung line with its band still clear, and 2,922 cold paints compared against incremental draws. It does not execute the CE rasterizer, the physical keypad, TI-OS or USB.

**Why two names?** CEdev's `TARGET8XP` sets the computer file name. Its `NAME` supplies `convbin -n`: TI variable names have only eight bytes, so the converter rejects a ten-character name. Both builds include the icon and appear as `SOULFALL` on the device. The raw image and map retain the SDK's `SOULFALL` base name. Only transfer **one** `.8xp` and the four AppVars. `.bin` is the linker image; `.map` lists hexadecimal section sizes and symbols. CEdev v13 uses `-g0` even for debug, so do not expect source-level stepping from `.debug`.

### Inspect the result

```sh
python3 tools/verify.py
python3 tools/verify.py --debug
wc -c bin/SOULFALLCE.8xp bin/SOULFALL.bin bin/debug/SOULFALLCE.8xp
grep -E '^\.(text|rodata|data|bss) ' bin/SOULFALL.map
sort -k2,2nr obj/src/*.su | head -10
```

For the standard 30 Hz build expect **30,569 B** release and **59,477 B** debug (16.5). The [runtime report](ENGINE.md) includes hashes, section lengths and the stack/memory interpretation. The verifier runs automatically on native builds, including an up-to-date one. It checks the single-program container, lengths, name, type, RAM flag, native marker, jump, icon header, version and TI checksum. It compares the uncompressed bytes or decoded ZX0 stream with the linker image and checks the v13 decompression code, addresses and sizes. It is **not** an emulator. `.su` lists individual compiler stack frames, not the deepest call chain. A data-only file such as `enemies.c` produces no `.su`.

### If a build fails

- `cedev-config` missing or wrong version: check `command -v cedev-config`, the `export`, CPU architecture and directory permissions. Don't substitute the system `clang` or GCC for `ez80-clang`.
- Missing includes or unresolved symbols: use `make -B V=1`. All native headers must come from the same SDK's `include/` or `src/` in the game. Check `lib/crt/crt0.src`, `lib/libload/{fileioc,graphx,keypadc}.lib`, `meta/ld.alm` and `meta/linker_script` under `cedev-config --prefix`. A calculator `.8xv` cannot replace a development `.lib`.
- `convimg` needs `icon.png` and `convbin` creates the `.8xp`. Do not transfer a failed or stale output. Restore the missing input or reinstall a clean SDK, then run `make clean && make`. Clean after replacing a toolchain in place.

## CEmu with your own ROM

Use a fresh dump of your **own TI-84 Plus CE with OS 5.3.6.0022**. No ROM or saved emulator state is included. Start with no `SFCEVA` or `SFCEVB`. From a checkout:

```sh
unzip -o release/SoulFallCE-16.5.zip 'libraries/*' -d build
unset AUTOTESTER_LIBS_GROUP
export AUTOTESTER_LIBS_DIR="$PWD/build/libraries"
export AUTOTESTER_ROM="/absolute/path/to/your/calculator.rom"
make test-rom
```

In the ZIP's `source/`, skip `unzip` and use `export AUTOTESTER_LIBS_DIR="$PWD/../libraries"`. Replace the ROM path. Use the supplied libraries when comparing pixels.

[autotest.json](../autotest.json) launches the program, enters Engine test, holds MODE to check that it pauses just once, lights Left and Enter together while paused, then releases both, resumes and goes back. It then changes text speed, starts a game, walks to the west wall, saves, exits, relaunches and checks that **Continue** restores the wall position. Its **17 comparisons** use CRC-32C over 8-bit VRAM, not PNG checksums. The panel checks use rows 0–99 and 132–239 separately so the live counter cannot affect them. This **ROM-based** test still needs to be run.

On hardware, back up saves first. Hold `ENTER` across launch, check the title doesn't select anything, then use `↑` from New Game and `2nd` for **Engine test**. Check the frame counter and individual and simultaneous key lights. Hold `MODE`: the display should pause once and retain the last number while the lights still respond. Release and press it again to resume. Try `DEL` to title and `CLEAR` to exit both running and paused. Check two saves at different positions, pausing mid-dodge, resuming and continuing after relaunch. Compare timing with the debug build; `Ticks` is the previous complete interval, not a CPU usage or FPS meter.

## Repackage from a checkout

Use the ZIP's `libraries/` directory or the extracted folder containing the individual [v15.0 AppVars](https://github.com/CE-Programming/libraries/releases/download/v15.0/clibs_separately_in_zip.zip). No network is needed when reusing the player ZIP.

```sh
make clean && make test && make
unzip -o release/SoulFallCE-16.5.zip 'libraries/*' -d build
python3 tools/package.py build/libraries bin/SoulFallCE-16.5.zip
unzip -t bin/SoulFallCE-12.2.zip
```

The script verifies the program, the installation sheet version and the four pinned library hashes, then includes the relinkable source, notices and `SHA256SUMS` for the five transfer files. To check an extracted ZIP, run `sha256sum -c SHA256SUMS` at its root. See [third-party notices](../licenses/NOTICE.txt) for corresponding sources and relinking.
