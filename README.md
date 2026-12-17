# SoulFallCE: The Tide Bell

SoulFallCE is a lightweight, performance-optimised Undertale-inspired RPG for the TI-84 Plus CE, written in C using the CE C/C++ Toolchain.

**[Download SoulFallCE 13.2](release/SoulFallCE-13.2.zip)** · [Install](docs/INSTALL.txt) · [Engine test](#engine-test) · [Charms](docs/CHARMS.md) · [Difficulty](docs/DIFFICULTY.md) · [The three echoes](docs/ECHOES.md) · [Field journal](docs/JOURNAL.md) · [Endings archive](docs/ARCHIVE.md) · [Daybreak](docs/DAYBREAK.md) · [Glass Shoal](docs/SHOAL.md) · [Glass Song](docs/RESONANCE.md) · [World map](docs/MAP.md) · [Movement](docs/MOVEMENT.md) · [Build on Debian](#develop-on-debian-linux) · [Measurements](docs/ENGINE.md) · [Renderer](docs/GRAPHICS.md)

**Phase 13: The Glass Song, the optional Tideglass resonance puzzle.** Version 13.2 hides a quiet song inside Glass Shoal: three glass stations — **Keel Pool**, **Lantern Pool** and **Dawn Shore** — sung in that order while **Tideglass** is worn and all three memory Echoes are carried. The order lives in one transient counter (`Game.shoal_step`, never saved); a wrong station scatters back to Keel with a clear restart message, missing prerequisites name themselves and change nothing, and leaving the room or starting again resets the sequence. Completing it sets the previously reserved progress **bit 7** (`SHOAL_RESONANCE`) exactly once and restores **+2 maximum HP** through the existing keeper ladder — permanent, once-only, non-farmable, Morrow-independent. Nothing existing moves: room ids, keeper ids, the six endings, `daybreak_ready`'s five conditions (resonance is never a DAYBREAK requirement), the 12-byte Player, the 18-byte record, `SAVE_VERSION` 1 and the six-bit archive are untouched; bit 7 is **not** a new save field, handcrafted 12.2 fixtures load byte-for-byte, and the downgrade stays one-way (12.2 → 13.2 supported; older binaries reject bit 7). The Field Journal gains one **Shoal: Quiet/Sung** line in the empty band, the sign carries the clue, and the stations draw with primitives only — no new art ids or sprite hashes. The [Resonance report](docs/RESONANCE.md) documents the puzzle, the counter, the reward, compatibility and the tests — 61 groups and 2,724 cold paints.

**Phase 12: Glass Shoal and Morrow, the optional eighth room and sixth keeper.** Version 12.2 opens a quiet landing beyond Bell Crown — **Glass Shoal**, reached through Crown's east door once **Vesper** is resolved (defeated or spared; the map line and the door show the shared lock from both sides) — home to **Morrow**, a glass-pool warden fought through the existing battle system only: two ACT choices, a wrong answer that costs no trust, retreat, defeat and a three-step peaceful route, with no reward beyond the one bit. Nothing existing moves: room ids 0–6, keeper ids 0–4, the five story-keeper endings, `daybreak_ready`'s five conditions, the 18-byte record, `SAVE_VERSION` 1, the six-bit archive and every art id and sprite hash are untouched. Endings read the new `STORY_KEEPERS` mask (bits 0–4) so Morrow can never change one; `ALL_KEEPERS` (bits 0–5) covers validation and the six-light HUD. The World Map grows to **eight nodes** (Shoal east of Crown, locked peach → open mint) and the Field Journal keeps **six one-line keeper rows**. One-way save compatibility is proven with handcrafted 11.2-era records. The [Shoal report](docs/SHOAL.md) documents the room, the warden, the masks, compatibility and the tests — 55 groups and 2,651 cold paints.

**Phase 11: DAYBREAK, the sixth ending.** Version 11.2 hides a genuine sixth ending behind five conditions met together at the final Tide Bell: every keeper spared, all three Echoes, all four caches, Pip's letter delivered and the chimes at three. One small pure helper (`daybreak_ready`) reads those five and nothing else — no difficulty, charm, HP or inventory — so all four charm states and all three Tide difficulties can reach it, and *Stay* still always watches. Ringing prefers DAYBREAK first, then REMEMBRANCE, then the original four exactly as before; missing any single condition keeps REMEMBRANCE independently reachable. The archive grows a sixth bit (the record stays seven bytes; mask `0x1f` → `0x3f`; 8.2–10.2 records load unchanged, older binaries reject bit 5 — one-way), the Endings gallery grows a sixth row **DAYBREAK** with the locked-row notice moved below it, and the title reads **Endings n/6**. The checkpoint is untouched: 11.2 loads every 10.2 save, and no save byte changed. The [Daybreak report](docs/DAYBREAK.md) documents the unlock rule, the exact priority table, the gallery layout, compatibility and the tests — 49 groups and 2,586 cold paints.

**Phase 10: Tideglass, the fourth charm.** Version 10.2 adds **Tideglass**, unlocked only after all three memory Echoes are collected: **+1 FIGHT damage and −1 incoming damage**, a hybrid of Lens's edge and Shell's guard that needs no keeper spared and changes no ending rule — the fifth ending still belongs to the Echoes and the spared keepers alone. The pause menu's charm row cycles **No charm → Shell → Lens → Tideglass → No charm**, skipping anything not unlocked (one press, one step), and its help line claims only what is true: the three Echoes are named while Tideglass is locked, and it reads plain switching once it is not. The three older charms keep their exact 1.0 effects and save values (0/1/2); Tideglass is byte 3 of the same `Player.charm` field — **no new save field, AppVar or save version**: 10.2 loads every 1.0–9.2 checkpoint, while an older binary rejects a save that carries Tideglass (one-way, documented in the [charms report](docs/CHARMS.md)). All three difficulties grant the same bonuses — incoming power 3/2/3/2 (Standard), 2/1/2/1 (Gentle), 4/3/4/3 (Tempest) on base-3 enemies, guards unchanged at 30/45/20 — proven across all twelve charm-and-difficulty combinations, with 45 test groups and 2,546 cold paints.

**Phase 9: three tide modes.** Version 9.2 turns the Options menu's binary Gentle toggle into a three-state tide selector — **standard** (the original combat, unchanged), **gentle** (less damage, 45-tick guard) and **tempest** (new: every projectile component +1 in its own direction, a 20-tick guard and one extra point of incoming power after charm mitigation). `2nd`/`ENTER`/`RIGHT` advances Standard → Gentle → Tempest → Standard, `LEFT` steps backward, simultaneous keys resolve as one deterministic step, and the label repaints immediately. The mode lives in the existing settings byte — no new `Game` field, save field or AppVar — Standard is the default, a New Game keeps your choice for the session, and Shell still subtracts one in every mode. Nothing else moves: spawn cadence, arena, enemy stats, ACT/Mercy/FIGHT and all five endings are untouched, proven by fifteen full route playthroughs (five endings × three modes). The [difficulty report](docs/DIFFICULTY.md) documents the exact values, controls and tests.

**Phase 8: the three echoes and the fifth ending.** Version 8.2 hides three memory fragments — a **Keel** on Wreck Beach, a **Lantern** in Lamplow and a **Dawn** in the Ink Grotto — each a gold-framed glyph you can read once for a short original text; collected, the glyph dims so it never looks available again. The Field Journal gains a compact **Echoes `0/3 … 3/3`** block reading the live save, and the Tide Bell gains a hidden fifth ending: with all three echoes held **and** every keeper spared, *Ring bell* plays **REMEMBRANCE** — Stay still always watches, and a peaceful run without the echoes still ends in CHORUS, so the original four are untouched. The ending archive grows a fifth bit (record format unchanged) and the Endings gallery grows a fifth row; the title reads **Endings n/5** (or `n/a` when the archive is unusable). The checkpoint stays 18 bytes, format 1, `Player` stays 12 bytes with the byte-8 field renamed `progress`; 1.0–7.2 saves load unchanged, while a save carrying echo bits is rejected by older binaries — one-way compatibility, documented honestly. The [echoes report](docs/ECHOES.md) documents the locations, dialogue, bit mapping, unlock rule and tests.

**Phase 7: the Field Journal.** Version 7.2 adds a read-only journal to the map route: `CLEAR` → **Map** → `2nd`/`ENTER` opens the **WORLD MAP** as before, and `2nd`/`ENTER` on the map opens the **FIELD JOURNAL** — your current room and objective, Pip's letter, the chime progress, all four treasure caches, both charms and which one is equipped, your pack and HP, and every keeper resolved, defeated or spared. It is computed live from your 12-byte save each time the screen opens: it stores nothing, writes no checkpoint, touches no AppVar, and `DEL`/`CLEAR` returns to the map with the route back through **Map** → **Resume** unchanged. The [Field Journal report](docs/JOURNAL.md) documents the controls, every derived value and the read-only guarantees.

**Phase 6: the ending archive and Endings gallery.** Version 6.2 remembers which endings you have seen (four then, five since 8.2), in two tiny AppVars (`SFCETA`/`SFCETB`) the game creates itself — never inside your save. A sixth title row, **Endings**, opens a read-only gallery: unlocked endings show their original title, lines and neutral art, locked rows say `Not yet discovered`, and a damaged or unreadable archive reports itself instead of pretending you have seen nothing. The final Tide Bell choice records the ending before the screen appears; if that write fails the screen says `Archive save failed - DEL: retry` and never claims otherwise. The save format is untouched — 1.0 through 5.2 checkpoints load as always, `Player` stays 12 bytes — and **the archive is not a checkpoint**: it holds no progress, cannot restore a game and costs nothing if deleted. The [ending archive report](docs/ARCHIVE.md) documents the record format, recovery rules and gallery controls.

Version 3.2 earlier rebuilt the renderer (only uncovered content is redrawn, both GraphX pages are reused per scene, and the LCD copy is deferred); full rooms fell from 65.7 ms to 19.9 ms mean in the simulated CEmu core. The [renderer report](docs/GRAPHICS.md) keeps those measurements.

The Tide Bell cracked last night, and its voice fell into your lamp. Carry it back to the tower across eight rooms, meet six keepers and decide who gets to hear the morning. You can finish without landing a single hit.

![SoulFallCE title screen with a lighthouse and the New Game menu](docs/images/title.png) ![The three chimes and sleeping keeper in Bellwood](docs/images/bellwood.png)

## Install on a TI-84 Plus CE

The only target is the **TI-84 Plus CE, TI-OS 5.3.6.0022**, with an eZ80 CPU, 320×240 colour display and physical keypad. The game is designed to run on the calculator alone, without an OS update, shell, Python app or compiler on that version. This is a native program, not TI-BASIC. It is not for the monochrome TI-84 Plus or the TI-84 Plus C Silver Edition. [Stock OS 5.5 and later do not directly run native C programs.](https://github.com/CE-Programming/toolchain/blob/v15.0/docs/static/getting-started.rst)

1. **Back up your calculator.** Download the ZIP above (on GitHub, use **Download raw file**) and extract it. Turn on the calculator and connect it with a USB data cable.
2. **Send these five files.** Use the transfer tool for your computer below. The ZIP includes the four shared libraries; keep any newer compatible copies you already have. Do not send the ZIP itself or the `source` folder.

   | On your computer | On the calculator | Destination |
   | --- | --- | --- |
   | `libraries/libload.8xv` | `LibLoad` | Archive |
   | `libraries/graphx.8xv` | `GRAPHX` | Archive |
   | `libraries/keypadc.8xv` | `KEYPADC` | Archive |
   | `libraries/fileioc.8xv` | `FILEIOC` | Archive |
   | `SOULFALLCE.8xp` | `SOULFALL` | **RAM** |

3. **Launch.** The file is `SOULFALLCE.8xp`, but TI program names have an eight-character limit. At the home screen, press `PRGM` → `EXEC` → `SOULFALL` → `ENTER`. Press `ENTER` again to run `prgmSOULFALL`, then release it. On [OS 5.3.x](https://github.com/CE-Programming/CEmu/blob/5b829bf73b02b517ecc93309763161d1d3750969/gui/qt/romselection.ui#L301) you don't need to type `Asm(` first.

### Transfer tools

- **Chromebook:** If TI Connect CE for ChromeOS is available on your device, use its file transfer view. Send each `.8xv` **separately**, then the `.8xp`. The [CE Libraries maintainers](https://github.com/CE-Programming/libraries/releases/tag/v15.0) warn that the ChromeOS app can miss files in `clibs.8xg`. If the device or school policy blocks USB access, use a supported computer instead.
- **Linux:** Use a [TiLP II](https://github.com/debrouxl/tilp_and_gfm) build with TI-84 Plus CE support. Start `tilp`, detect the calculator on **DirectLink / USB**, and drag files from the local pane to **Variables** or use **Send**. Check the device and USB permissions if detection fails.
- **Windows or macOS:** Open [TI Connect CE](https://education.ti.com/en/products/computer-software/ti-connect-ce-sw) → **Calculator Explorer**. Drag in the files, check the destinations and choose **Send**.

**Trouble starting?** Check `2nd` → `+` (MEM) → **Mem Mgmt/Del**. If `SOULFALL` is starred under Programs, press `ENTER` on it to unarchive it. Leave the libraries archived. Aim for **60 KB of free RAM after transfer** so the compressed program and libraries have room to run; this is a margin, not an exact minimum. For a missing-library message, check all four AppVars and resend the named library.

## Play

| Key | Action |
| --- | --- |
| Arrows | Walk, dodge or change the highlighted choice. Hold to move; tap for menu steps. |
| `2nd` or `ENTER` | Inspect, confirm, reveal the current text page, advance, or stop the FIGHT marker. |
| `DEL` | Back out of a submenu or cancel a dialogue choice. At the battle command row, pause. From Engine test, return to the title. At the title, quit. |
| `CLEAR` | Pause or resume the adventure. From the title or Engine test, exit to the calculator. |
| `MODE` | In Engine test only, pause or resume the counter display. |

Walk up to a spark and watch the prompt at the bottom — the hero turns to face it before the dialogue opens. Walking east? You face east; holding a diagonal steps one axis at a time at normal speed, so no direction is faster than another. Talk to Pip before heading east from Wreck Beach. Follow the mint arrows between rooms; inspect a closed gate for a clue. The spring in Lamplow restores all HP.

Press `CLEAR` while walking to open the pause menu, choose **Map** to see where the passages actually go — open (mint) versus story-locked (peach) — and which keepers still stand between you and the tower; `DEL` or `CLEAR` returns to the menu with **Map** still selected. From the map, `2nd`/`ENTER` opens the **Field Journal**: room, objective, letter, chimes, caches, echoes found, charms, pack, HP and all six keepers at a glance, read live from your save; `DEL` or `CLEAR` takes you back to the map.

At the title, the sixth row **Endings** opens your archive of seen endings — six rows since 11.2, unlocked ones viewable, locked ones dim — with no save required. `DEL` or `CLEAR` returns to the title with **Endings** still selected; nothing in there reads or writes your checkpoint.

![Pip asks you to carry a letter to Fen](docs/images/pip.png) ![The harbour at Lamplow with a spring, sign and three open exits](docs/images/lamplow.png)

### Keepers

- **ACT** gives a clue and two actions. Earn trust to shorten the next attack. When all the trust squares light up, choose **MERCY → Spare**. A wrong answer costs a turn, not the whole conversation.
- **FIGHT** starts a moving marker. Press confirm in the mint stripe for maximum damage. A hit resets trust.
- **ITEM** uses a brine bun (+9 HP) or glow tea (+18 HP). **MERCY → Retreat** leaves a fight unfinished, except at the last keeper.
- **Dodge** by moving the gold light between the red sparks until the timer empties. Getting hit grants a short guard. **Retry** restores full HP and the items you had when that encounter started.

![Clack offers four battle commands](docs/images/clack.png) ![Dodging Vesper's storm with the gold light](docs/images/dodge.png)

Clearing a keeper raises your maximum HP by two and heals up to six HP. Spared keepers remain in the world. The letter delivery and a hidden Lens unlock two different charms; switch between them in the field pause menu. Your choices at the tower and the voices left along the way lead to **six endings** since 11.2 — the original four, the hidden REMEMBRANCE (all three [echoes](docs/ECHOES.md) and every keeper spared) and the secret DAYBREAK (all five conditions in the [Daybreak report](docs/DAYBREAK.md)) — the optional sixth keeper, Morrow, is never one of them.

In **Options**, turn on **Text: instant** or **Tide: gentle** (less damage, longer guard). These settings last until you exit the program.

## Save, continue and quit

- **While walking**, press `CLEAR` → **Save** → `2nd`. Look for **Saved**. There is **one manual checkpoint**, no autosave. You can pause dialogue and battles, but you must return to the field to save.
- Choose **Go to title** and confirm. Use **Continue** to load, or `CLEAR` at the title to quit. **New Game** doesn't erase your checkpoint unless you save over it.
- Version 11.2 reads the same save format as 1.0 through 10.2: every one of those checkpoints loads unchanged, and 11.2 writes the same 18-byte record — no field moved and none was added. Saves alternate between `SFCEVA` and `SFCEVB`. These are not installation files. **Back up both AppVars if present**, particularly before clearing RAM. New writes go to RAM, not automatically to Archive. **Downgrade note:** checkpoints are interchangeable with 10.2 in both directions (no save byte changed in 11.2); the ending archive is one-way — a binary older than 11.2 rejects an archive record carrying the Daybreak bit, and a binary older than 8.2 rejects echo bits; copy the save back to 11.2 before loading it there.
- The ending archive (`SFCETA`/`SFCETB`, see [docs/ARCHIVE.md](docs/ARCHIVE.md)) is created automatically when you finish a run and is **not a checkpoint**: it stores only which endings you have seen, never progress, and deleting it never affects a save.
- The Field Journal (see [docs/JOURNAL.md](docs/JOURNAL.md)) stores **nothing at all** — no fields, no AppVar, no third archive — it only reads the live save while the screen is open.
- **Backup found** means one copy was unusable. Continue, check your progress and save again to repair the backup. **Save damaged** means neither could be loaded. Keep copies before starting over. If a save fails, do not assume progress was recorded.

## Engine test

Choose **Engine test** on the title (fifth row, just above **Endings**) with `2nd` or `ENTER`. From **New Game**, `↑` wraps to **Endings** and `↑` again reaches **Engine test**. The test does not write a checkpoint.

![Engine test running with Down and Right lit](docs/images/engine-test.png) ![Same counter paused with Left and Enter lit](docs/images/engine-paused.png)

1. **Running:** Check that the frame number advances. It counts completed engine steps since launch, including time on the title. **Target** is the configured rate, not a measured FPS reading. The debug build also displays the last frame's duration in crystal ticks.
2. **Press, hold and release:** Try the arrows, `2nd` and `ENTER`, alone or together. The lights follow the sampled keys. Holding a menu key should not repeat its action.
3. **Pause:** Tap `MODE`. The status changes to **Paused** and the displayed number stays put. The lights still respond. Release and press `MODE` again to resume. The number jumps to the current frame because the engine keeps polling and pacing while paused.
4. **Leave:** Running or paused, `DEL` returns to the title with **Engine test** selected. `CLEAR` exits directly.

## Phase 2 runtime

The C11 runtime drives both the test and the existing adventure. There is no separate desktop game or new graphics framework.

| Module in `src/` | Responsibility |
| --- | --- |
| `main.c`, `engine.c` | Check the eZ80 ABI and rate, initialise once, run **input → update → render if dirty → timing**, then restore the LCD on exit or error. |
| `input.c`, `input.h` | One KeypadC scan per step. Two byte-wide banks track nine keys in four bytes. Held and changed bits give independent press and release edges. Launch holds don't select a menu item. |
| `game.c` | `BOOT` checks for a checkpoint and enters `TITLE`. The menu leads to `TEST` or the existing game. `PAUSED` retains the interrupted scene and cursor. Invalid cursors or resume targets cause a controlled exit. `EXIT` skips drawing and waiting. |
| `render.c`, `ui.c` | GraphX uses the two LCD pages. The test copies only the counter, changed keys and status on transitions. Idle menus and an unchanged paused test do not redraw. |
| `timing.c` | The CE's 32,768 Hz clock drives integer intervals and a bounded wait. Default **30 updates/s**; `make FPS=25` changes the target (20–30). A late redraw never triggers a burst of catch-up steps. Lower rates also slow frame-based gameplay. |

See the [runtime notes and measurements](docs/ENGINE.md) for the trade-offs, rollover handling and memory budget. FileIOC still handles the two save AppVars.

## Develop on Debian Linux

Use the computer for building, testing and transfer only. Python verifies and packages native builds. `make test` runs isolated C assertions on Linux, without a calculator SDK or ROM.

On an x86-64 Chromebook, enable the Linux development environment, open Terminal and work in **Linux files**. Use paths without spaces. The [build guide](docs/BUILD.md) gives the exact download and checksum for the [CE C/C++ Toolchain v13.0 Linux SDK](https://github.com/CE-Programming/toolchain/releases/tag/v13.0), explains its layout and covers clean builds, packaging and CEmu. See also the [toolchain repository](https://github.com/CE-Programming/toolchain) and [official documentation](https://ce-programming.github.io/toolchain/).

From the checkout root (or `source/` in the player ZIP), with CEdev extracted as in the guide:

```sh
sudo apt update
sudo apt install build-essential ca-certificates curl git python3 unzip libtinfo6 libzstd1 zlib1g
export PATH="$HOME/ce-sdk-13/CEdev/bin:$PATH"
make version    # SoulFallCE 12.2, CE C/C++ Toolchain v13.0
make clean      # remove bin/, obj/ and build/check
make test       # engine and game tests, GCC with ASan and UBSan
make            # release:     bin/SOULFALLCE.8xp (ZX0)
make debug      # development: bin/debug/SOULFALLCE.8xp (uncompressed)
```

Both builds are native and use the same calculator name, `SOULFALL` (eight-character limit). Transfer **one** `.8xp` plus the libraries above, never the `.bin`, `.map` or `.debug` files.

## Status and verification

The [13.2 ZIP](release/SoulFallCE-13.2.zip) contains the **29,142-byte** native release, CE Libraries v15.0, checksums, buildable source and notices. Earlier releases: [12.2](release/SoulFallCE-12.2.zip), [11.2](release/SoulFallCE-11.2.zip), [10.2](release/SoulFallCE-10.2.zip), [9.2](release/SoulFallCE-9.2.zip), [8.2](release/SoulFallCE-8.2.zip), [7.2](release/SoulFallCE-7.2.zip), [6.2](release/SoulFallCE-6.2.zip), [5.2](release/SoulFallCE-5.2.zip), [4.2](release/SoulFallCE-4.2.zip), [3.2](release/SoulFallCE-3.2.zip), [3.1](release/SoulFallCE-3.1.zip), [2.1](release/SoulFallCE-2.1.zip), [1.1](release/SoulFallCE-1.1.zip) and [1.0](release/SoulFallCE-1.0.zip). The [Phase 1 audit](docs/AUDIT.md) describes 1.1.

- **Linux:** 61 test groups passed under AddressSanitizer and UndefinedBehaviorSanitizer (2,724 cold paints; 49 in 11.2), including the Phase 13 Glass Song groups (the runtime bit contract beside the static asserts, `resonance_ready` over every Echo/charm/room/Morrow combination, the real field sequence with wrong-order scatters and fail-closed messages, the exact +2 HP reward at three levels with save round-trip, the transient counter across dialogue, pause, a Morrow retreat, crossings, title and Continue, handcrafted 12.2 fixtures with the bit-7 gates in both directions, and the dormant/lit/sung station renderer with the journal line), including the Phase 12 Glass Shoal groups (the eighth room's reciprocal landing and shared Vesper gate, the full optional Morrow encounter from wrong ACT through retreat, defeat and the three-step peaceful route, handcrafted 11.2 records through the new validator, the exhaustive ending matrix with Morrow unresolved, defeated and spared, the eight-node map and six-row journal, and the Shoal renderer's cold/incremental equality), including the four-charm unlock table and cycle (every unlock subset, one step per press, corrupt-value recovery), FIGHT bonuses +0/+2/+1 through the real strike, the exact 3×4 charm-by-difficulty power table with all five enemies in range, Tideglass handcrafted old-save round trips and rejections, all three charm help states in the renderer, the three-state Tide selector and all seven attack patterns no-hit in all three difficulty modes (eighteen full route playthroughs covering all six endings), all 262,144 transitions between 512 input combinations, timer rollover, pause, invalid states, shutdown, four routes plus full REMEMBRANCE and DAYBREAK playthroughs (the Daybreak route twice, the second collecting the three Echoes last in reverse order), the Daybreak five-prerequisite decision matrix with every charm and every difficulty, save failures, the ending-archive integrity suite (both AppVars, CRC/sequence validation, ambiguous orderings, every I/O failure path, the fifth and sixth bits, old masks and id bounds), the six-row title and six-row gallery behaviour (row 6 select and wrap, locked styling, `Endings n/6` and `n/a`), the Field Journal route and scene guards (byte-for-byte `Player` preservation, all 16 cache combinations, every keeper state) plus its renderer columns, the three fragment appearances, live vs archived REMEMBRANCE and DAYBREAK with byte-identical incremental and cold frames, the complete movement/facing suite, pixel-exact four-direction sprite frames and the world-map suites. `make check` runs the same suite as `make test`, and GCC's static analyzer reports nothing at `-O1` and `-O2`.
- **Native builds:** CEdev v13 release (29,142 bytes) and debug (56,572 bytes) passed format, checksum and payload comparisons. The engine and game together have **381 bytes of writable static data** (the Phase 13 budget is 400; Phases 7 through 12 ended at 380), and the largest measured stack frame is still `save_write` at 52 bytes. The release sits **358 bytes under** the 29,500-byte target — measured with `tools/verify.py` on `bin/SOULFALLCE.8xp` after the ZX0 step. This is **not** total RAM use: the expanded image, libraries, stack and OS also need space.
- **CEmu core with simulated OS calls:** Up to 4.2 the native release reproduced all four recorded routes plus five extra replays with zero live-state differences against 3.2 (only the player's sprite box and the version text differ on screen), passed 19 screen checks and restored a 1.1 checkpoint; the 30 Hz test averaged 33.33 ms per step. **Phases 5, 6 and 7 could not repeat these native runs:** the runner needs a TI-OS ROM, none is available from permitted sources, and the CEmu GUI needs Qt packages this environment cannot install, so `autotest.json` keeps its four placeholder CRCs pending recapture. The four-ending routes, archive writes and save behaviour are asserted by the preserved host suites instead. See [test conditions, SDK provenance and limits](docs/ENGINE.md).
- **Not verified:** Launch on a real TI-OS ROM, USB transfer, VAT/flash behaviour, physical keypad or hardware timing, native VRAM CRCs for the new map stages, and a native world-map screenshot (the emulator path above is ROM-blocked; host pixel tests cover the map instead). `make test-rom` is the separate [own-ROM test](docs/BUILD.md#cemu-with-your-own-rom).

Game, story and pixel art: **fallendrake0-droid**. Built with CEdev, GraphX, KeypadC, FileIOC and LibLoad. The release uses **ZX0** compression. [Third-party notices and corresponding source](licenses/NOTICE.txt).
