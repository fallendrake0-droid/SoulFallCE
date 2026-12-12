# SoulFallCE: The Tide Bell

SoulFallCE is a lightweight, performance-optimised Undertale-inspired RPG for the TI-84 Plus CE, written in C using the CE C/C++ Toolchain.

The Tide Bell cracked last night, and its voice fell into your lamp. Carry it back to the tower across seven rooms, meet five keepers and decide who gets to hear the morning. You can finish without landing a single hit.

**[Download SoulFallCE 1.1](release/SoulFallCE-1.1.zip)** · [Quick install](docs/INSTALL.txt) · [Build on Debian](#develop-on-debian-linux) · [Phase 1 audit](docs/AUDIT.md)

![SoulFallCE title screen with a lighthouse and the New Game menu](docs/images/title.png) ![The three chimes and sleeping keeper in Bellwood](docs/images/bellwood.png)

## Install on a TI-84 Plus CE

The only target is the **TI-84 Plus CE, TI-OS 5.3.6.0022**, with an eZ80 CPU, 320×240 colour display and physical keypad. After transfer the game runs on the calculator alone. No OS update, shell, Python app or compiler is needed to play on that version. This is a native program, not TI-BASIC. It is not for the monochrome TI-84 Plus or the TI-84 Plus C Silver Edition. [Stock OS 5.5 and later do not directly run native C programs.](https://github.com/CE-Programming/toolchain/blob/v15.0/docs/static/getting-started.rst)

1. **Back up your calculator.** Download the ZIP above (on GitHub, use **Download raw file**) and extract it. Turn on the calculator and connect it with a USB data cable.
2. **Send these five files.** Use the transfer tool for your computer below. The ZIP includes the four shared libraries; keep any newer compatible copies you already have. Do not send the ZIP itself or the `source` folder.

   | On your computer | On the calculator | Destination |
   | --- | --- | --- |
   | `libraries/libload.8xv` | `LibLoad` | Archive |
   | `libraries/graphx.8xv` | `GRAPHX` | Archive |
   | `libraries/keypadc.8xv` | `KEYPADC` | Archive |
   | `libraries/fileioc.8xv` | `FILEIOC` | Archive |
   | `SOULFALL.8xp` | `SOULFALL` | **RAM** |

3. **Launch.** At the home screen, press `PRGM` → `EXEC` → `SOULFALL` → `ENTER`. Press `ENTER` again to run `prgmSOULFALL`, then release it. On [OS 5.3.x](https://github.com/CE-Programming/CEmu/blob/5b829bf73b02b517ecc93309763161d1d3750969/gui/qt/romselection.ui#L301) you don't need to type `Asm(` first.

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
| `DEL` | Back out of a submenu or cancel a dialogue choice. At the battle command row, pause. |
| `CLEAR` | Pause or resume. From the title screen, exit to the calculator. |

Walk up to a spark and watch the prompt at the bottom. Talk to Pip before heading east from Wreck Beach. Follow the mint arrows between rooms; inspect a closed gate for a clue. The spring in Lamplow restores all HP.

![Pip asks you to carry a letter to Fen](docs/images/pip.png) ![The harbour at Lamplow with a spring, sign and three open exits](docs/images/lamplow.png)

### Keepers

- **ACT** gives a clue and two actions. Earn trust to shorten the next attack. When all the trust squares light up, choose **MERCY → Spare**. A wrong answer costs a turn, not the whole conversation.
- **FIGHT** starts a moving marker. Press confirm in the mint stripe for maximum damage. A hit resets trust.
- **ITEM** uses a brine bun (+9 HP) or glow tea (+18 HP). **MERCY → Retreat** leaves a fight unfinished, except at the last keeper.
- **Dodge** by moving the gold light between the red sparks until the timer empties. Getting hit grants a short guard. **Retry** restores full HP and the items you had when that encounter started.

![Clack offers four battle commands](docs/images/clack.png) ![Dodging Vesper's storm with the gold light](docs/images/dodge.png)

Clearing a keeper raises your maximum HP by two and heals up to six HP. Spared keepers remain in the world. The letter delivery and a hidden Lens unlock two different charms; switch between them in the field pause menu. Your choices at the tower and the voices left along the way lead to **four endings**.

In **Options**, turn on **Text: instant** or **Tide: gentle** (less damage, longer guard). These settings last until you exit the program.

## Save, continue and quit

- **While walking**, press `CLEAR` → **Save** → `2nd`. Look for **Saved**. There is **one manual checkpoint**, no autosave. You can pause dialogue and battles, but you must return to the field to save.
- Choose **Go to title** and confirm. Use **Continue** to load, or `CLEAR` at the title to quit. **New Game** doesn't erase your checkpoint unless you save over it.
- Version 1.1 keeps the 1.0 save format. Saves alternate between `SFCEVA` and `SFCEVB`. These are not installation files. **Back up both AppVars if present**, particularly before clearing RAM. New writes go to RAM, not automatically to Archive.
- **Backup found** means one copy was unusable. Continue, check your progress and save again to repair the backup. **Save damaged** means neither could be loaded. Keep copies before starting over. If a save fails, do not assume progress was recorded.

## Develop on Debian Linux

The aim is responsive play with room left for TI-OS, the shared libraries and saves. The game uses C11, GraphX for drawing, KeypadC for input and FileIOC for save AppVars. Python only checks and packages builds on the computer. The host tests are not a desktop version of the game.

On an x86-64 Chromebook, enable the Linux development environment, open Terminal and work in **Linux files**. Use paths without spaces. The [build guide](docs/BUILD.md) gives the exact download and checksum for the [CE C/C++ Toolchain v13.0 Linux SDK](https://github.com/CE-Programming/toolchain/releases/tag/v13.0), explains its layout and covers clean builds, packaging and CEmu. See also the [toolchain repository](https://github.com/CE-Programming/toolchain) and [official documentation](https://ce-programming.github.io/toolchain/).

From the checkout root (or `source/` in the player ZIP), with CEdev extracted as in the guide:

```sh
sudo apt update
sudo apt install build-essential ca-certificates curl git python3 unzip libtinfo6 libzstd1 zlib1g
export PATH="$HOME/ce-sdk-13/CEdev/bin:$PATH"
make version    # SoulFallCE 1.1, CE C/C++ Toolchain v13.0
make clean      # remove bin/, obj/ and build/check
make check      # host logic and save-failure tests; no CEdev or ROM needed
make            # release:    bin/SOULFALL.8xp (ZX0)
make debug      # development: bin/debug/SOULFALL.8xp (uncompressed)
```

Both builds are native and use the same calculator name, `SOULFALL` (eight-character limit). Transfer **one** `.8xp` plus the libraries above, never the `.bin`, `.map` or `.debug` files.

## Status and verification

**1.1 is a build and bug-fix update.** It preserves the existing game, all four endings and manual checkpoints. The ZIP contains the 19,548-byte release program, CE Libraries v15.0, checksums, relinkable source and notices. The previous [1.0 archive](release/SoulFallCE-1.0.zip) is retained for comparison.

- Both builds passed native format, checksum and payload checks. The host tests passed with AddressSanitizer and UndefinedBehaviorSanitizer.
- An instrumented CEmu eZ80 core ran the packed game to all four endings **with simulated OS calls**. The [audit](docs/AUDIT.md) records build provenance, memory use and what was tested.
- **Not verified:** booting a real TI-OS ROM, USB transfer or physical hardware. Full scene changes can take longer than one update. Use [the ROM test instructions](docs/BUILD.md#cemu-with-your-own-rom) with your own dump.

Game, story and pixel art: **fallendrake0-droid**. Built with CEdev, GraphX, KeypadC, FileIOC and LibLoad. The release uses **ZX0** compression. [Third-party notices and corresponding source](licenses/NOTICE.txt).
