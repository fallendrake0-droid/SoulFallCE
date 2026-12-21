# SoulFallCE: The Tide Bell — final release guide (16.6)

This is the definitive guide to the final edition of SoulFallCE. It
is written for someone who has never seen this repository: what the
game is, what you need to play it, how to install and start, how the
systems fit together, how to protect your saves, where the technical
documentation lives and how to verify what you downloaded. Developers
should also read [PROJECT_HANDOVER.md](PROJECT_HANDOVER.md).

## 1. What SoulFallCE is

SoulFallCE is an original, lightweight, Undertale-inspired role-playing
game for the **TI-84 Plus CE** graphing calculator, written in C for
the eZ80 processor. You carry the voice of a cracked bell back across
an island of eight rooms, meet six keepers, fight (or befriend) them,
collect letters, chimes, treasures and memories, and reach one of
seven endings. You can finish the game without landing a single hit —
mercy is a first-class path, not a gimmick.

The whole game runs on the calculator alone: no computer, no shell,
no Python app and no OS update are required to play.

## 2. Supported calculator and operating system

- **Calculator:** TI-84 Plus CE (eZ80, 320×240 colour LCD, physical
  keypad).
- **Operating system:** TI-OS **5.3.6.0022** — the version this game
  is built and verified against. See
  [COMPATIBILITY.md](COMPATIBILITY.md) for what is and is not claimed
  about other OS versions.
- **Not supported:** the monochrome TI-84 Plus, TI-84 Plus C SE, or
  any non-CE model. Details and downgrade notes:
  [COMPATIBILITY.md](COMPATIBILITY.md).

## 3. What files the player needs

From `SoulFallCE-16.6.zip` you send exactly five files to the
calculator:

| File in the ZIP | What it is | Where it goes |
| --- | --- | --- |
| `SOULFALLCE.8xp` | The game (shows up as `SOULFALL`, 8-character limit) | RAM (runnable) |
| `libraries/libload.8xv` | Runtime loader | Archive |
| `libraries/graphx.8xv` | Graphics library | Archive |
| `libraries/keypadc.8xv` | Keypad library | Archive |
| `libraries/fileioc.8xv` | Save-file library | Archive |

Everything else in the ZIP (source, tests, documentation, licences,
checksums) stays on your computer. You never need a network
connection after downloading: the package is self-contained.

## 4. How to install

The full instructions, including per-platform transfer notes for
Windows/macOS (TI Connect CE), Linux (TiLP II) and Chromebook, are in
[INSTALL.txt](INSTALL.txt). In short:

1. **Back up your calculator first** (see §11).
2. Extract the ZIP on your computer.
3. Send the four `.8xv` libraries to **Archive**.
4. Send `SOULFALLCE.8xp` to **RAM**.
5. On the calculator: `PRGM` → select `SOULFALL` under `EXEC` →
   `ENTER` → `ENTER` again to run.

If `SOULFALL` is archived, unarchive it (only it — not the four
libraries) in `2nd` `+` → `Mem Mgmt/Del`. Aim for roughly 60 KB free
RAM after transferring.

## 5. How to launch and start

Running `prgmSOULFALL` opens the title screen: a lighthouse, a menu
and a starlit sky. Choose **New Game** to begin, or **Continue** if a
verified checkpoint exists. **Options** holds the text speed and the
three Tide difficulty modes; **Credits** and **Endings** (your
ending archive) sit below them; **Engine test** is a diagnostic
screen. `CLEAR` at the title exits to the calculator.

## 6. Controls

| Key | Action |
| --- | --- |
| Arrows | Walk, dodge, or move the highlighted choice (hold to walk, tap for menu steps) |
| `2nd` or `ENTER` | Inspect a nearby spark, confirm, reveal/advance dialogue text, stop the FIGHT marker |
| `DEL` | Back out of a submenu or cancel a choice; in battle, pause; from Engine test, return to title |
| `CLEAR` | Pause/resume the adventure; from the title or Engine test, exit to the calculator |
| `MODE` | Engine test only: pause/resume the counter display |

The hero turns to face what you walk toward; the prompt at the
bottom of the screen tells you what `2nd` would do there.

## 7. Game systems (spoiler-light)

- **The world:** eight rooms with distinct themes, connected by
  doors — some locked by story progress. The pause menu's **Map**
  shows the real connection state; the **Journal** shows your
  progress read-only.
- **The keepers:** six characters, each with dialogue, an encounter
  and a resolution. Every encounter can be fought (FIGHT), talked
  around (ACT builds trust → MERCY → Spare), or fled (MERCY →
  Retreat). Items (brine bun, glow tea) heal.
- **Difficulty and charms:** three Tide modes (Standard, Gentle,
  Tempest) in Options, and four charms cycled from the pause menu,
  each with combat effects and a Journal name.
- **Collectibles:** four treasure caches, three memory echoes, Pip's
  letter, three chimes and a hidden song — each feeds an ending
  condition or a permanent bonus. Nothing can be farmed twice.
- **Endings:** seven in total. The ending screen you reach is
  recorded in the ending archive (independent of your save), viewable
  later from the title's **Endings** row. Exact requirements are
  deliberately not spelled out here; the reports in `docs/` document
  them for maintainers.

## 8. Saving and continuing

There is **one manual checkpoint, no autosave**: while walking, press
`CLEAR` → **Save** → confirm, and wait for *Saved*. The checkpoint
lives in two alternating AppVars, `SFCEVA` and `SFCEVB`. **Continue**
on the title only ever loads a checkpoint that has passed its
integrity check.

## 9. The ending archive

When you finish a run, the ending you reached is recorded in a
separate pair of AppVars, `SFCETA` and `SFCETB`. This archive:

- stores **only which endings you have seen** — never progress;
- is independent of the checkpoint (deleting it never affects a save;
  losing your save never erases your endings);
- drives the title's **Endings n/7** gallery.

## 10. Backup instructions

Before any RAM clear, OS change or experiment:

1. Connect the calculator.
2. In TI Connect CE (or TiLP), open the calculator's Variables.
3. Copy all four game AppVars to your computer: `SFCEVA`, `SFCEVB`,
   `SFCETA`, `SFCETB`.
4. Keep them somewhere safe — they are tiny (18-byte and 7-byte
   records inside).

Restoring is the reverse: send the copies back. Never clear RAM
"to fix something" before you have these files.

## 11. Known compatibility limitations

- Hardware/emulator testing was **not performed** for the final
  release: no TI-OS ROM, CEmu or calculator was available in the
  release environment. All verification is host-side (tests,
  sanitizers, static analysis, byte-level build reproduction). The
  four screen checksums used by the optional ROM test remain marked
  UNVERIFIED. See [RELEASE_AUDIT.md](RELEASE_AUDIT.md).
- TI-OS 5.5+ does not launch this program directly (native eZ80
  programs require compatible OS handling — see
  [COMPATIBILITY.md](COMPATIBILITY.md)).
- No claim is made for any calculator or OS version other than the
  TI-84 Plus CE on 5.3.6.0022.

## 12. Troubleshooting

The full guide — program missing from PRGM, missing libraries, low
RAM, transfer failures, save and archive messages, screen corruption
and build failures — is [TROUBLESHOOTING.md](TROUBLESHOOTING.md).
Never delete your save files as a first resort: back them up first.

## 13. Where the technical documentation lives

| Question | Document |
| --- | --- |
| Install/play/save instructions | [INSTALL.txt](INSTALL.txt) |
| Build from source | [BUILD.md](BUILD.md) |
| Runtime, timing, memory, measurements | [ENGINE.md](ENGINE.md) |
| Renderer internals | [GRAPHICS.md](GRAPHICS.md) |
| Movement rules | [MOVEMENT.md](MOVEMENT.md) |
| World map / Journal / endings archive | [MAP.md](MAP.md), [JOURNAL.md](JOURNAL.md), [ARCHIVE.md](ARCHIVE.md) |
| Story systems (echoes, charms, Daybreak, Shoal, Glass Song, Tidelight) | [ECHOES.md](CHARMS.md), [DAYBREAK.md](DAYBREAK.md), [SHOAL.md](SHOAL.md), [RESONANCE.md](RESONANCE.md), [TIDELIGHT.md](TIDELIGHT.md) |
| Combat, difficulty, world/story audits | [COMBAT.md](COMBAT.md), [DIFFICULTY.md](DIFFICULTY.md), [STORY_WORLD.md](STORY_WORLD.md) |
| Save reliability and formats | [SAVE_RELIABILITY.md](SAVE_RELIABILITY.md) |
| Performance and profiling | [OPTIMISATION.md](OPTIMISATION.md) |
| Final release audit and handover | [RELEASE_AUDIT.md](RELEASE_AUDIT.md), [PROJECT_HANDOVER.md](PROJECT_HANDOVER.md) |
| Version history | [../CHANGELOG.md](../CHANGELOG.md) |

## 14. How to verify your download

1. The ZIP ships with a published SHA-256: compare it with
   `release/SoulFallCE-16.6.zip.sha256` (or the GitHub release
   checksum) using `sha256sum` / `certutil -hashfile`.
2. Inside the ZIP, `SHA256SUMS` covers the program and the four
   libraries: extract, then run `sha256sum -c SHA256SUMS`.
3. The program's own size and hash are recorded in
   `release/SoulFallCE-16.6.json` (the machine-readable manifest).

## 15. Reporting a genuine bug

Open a GitHub issue on `fallendrake0-droid/SoulFallCE` with:

- calculator model and exact OS version (`2nd` `+` → `About`);
- what you did, what you expected, what happened;
- whether a save was involved (do **not** send your `SFCEVA/B` or
  `SFCETA/B` files unless asked, and redact nothing else private);
- if it is a build problem: your OS, compiler versions and the exact
  command that failed.

The project is in maintenance-only status: genuine bugs,
compatibility problems and reliability regressions are addressed;
no new content is planned. See [PROJECT_HANDOVER.md](PROJECT_HANDOVER.md)
for the maintenance policy.
