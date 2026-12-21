# SoulFallCE troubleshooting

Each problem below is actionable. **Never delete your save files as a
first resort** — back them up first (see
[FINAL_RELEASE.md](FINAL_RELEASE.md) §10).

## The program is missing from PRGM

- Confirm `SOULFALLCE.8xp` finished transferring (the transfer tool
  reported success and the file appears under Variables on the
  calculator).
- The program is named `SOULFALL` on the calculator (8-character
  limit) — look for that, not `SOULFALLCE`.
- If it is not under `PRGM` → `EXEC`, check `2nd` `+` → `Mem Mgmt/Del`
  for `SOULFALL`: it exists but may be **archived** (see below) or
  memory may be full.

## The program is archived and will not run

Archived programs cannot run directly on this OS setup. In
`2nd` `+` → `Mem Mgmt/Del`, select `SOULFALL` and unarchive it. Do
**not** unarchive or delete the four libraries — they belong in
Archive. After unarchiving, run it from `PRGM` → `EXEC` as usual.

## A missing-library error appears at launch

The game needs all four runtime libraries: `LibLoad`, `GRAPHX`,
`KEYPADC`, `FILEIOC` (sent from `libraries/` in the ZIP). Send any
missing `.8xv` to **Archive**, then rerun. If a library is present
but an older incompatible version, the loader reports it — send the
copies from this release's ZIP; keeping compatible newer versions is
fine.

## Incorrect operating system version

The game targets TI-OS **5.3.6.0022** and is not claimed to work on
other versions (see [COMPATIBILITY.md](COMPATIBILITY.md)). TI-OS 5.5+
does not launch it directly. Do not downgrade an OS just to play —
downgrading has its own risks and is not part of any support path.

## Insufficient free RAM

Aim for ~60 KB free RAM *after* transferring the program. Free RAM
by deleting things you no longer need (check `Mem Mgmt/Del`). Do not
delete `SFCEVA`, `SFCEVB`, `SFCETA` or `SFCETB` — those are your save
and ending archive. Archiving large unrelated programs frees RAM.

## Failed transfer

- Reconnect the USB data cable (data cable, not charge-only).
- Retry the send; watch for the tool's success message.
- On Linux, if the calculator is not detected, check TiLP II device
  permissions (udev rules for TI graphing calculators) and that no
  other program (another TiLP instance, a sync tool) holds the device.
- On Chromebook, if USB is blocked, try the TI Connect CE for
  ChromeOS app or a different host machine.

## USB permission issue (Linux)

TI-84 Plus CE detection needs udev rules allowing the device node
(usually provided by the `tilp`/`libticalcs` packages). After
installing them, replug the calculator and restart TiLP II. Running
TiLP as root is a last resort, not a fix.

## Missing AppVars (no Continue, no Endings)

- **Continue greyed out / no checkpoint:** either you have never
  saved in this copy, or both `SFCEVA`/`SFCEVB` are gone (RAM clear).
  There is no autosave — play to a safe spot and save manually.
- **Endings shows 0/7 but you finished runs:** `SFCETA`/`SFCETB`
  were deleted or never transferred back after a RAM clear. Restoring
  the backed-up pair restores the gallery.
- Never delete one of a pair "to clean up": both copies are how
  recovery works.

## Damaged checkpoint ("Save damaged")

Neither checkpoint copy passed its integrity check. The game will
not load it and will not claim progress was saved. If you have a
backup of `SFCEVA`/`SFCEVB`, restore it. If you do not, the game
continues from the title as if no save exists — your ending archive
is unaffected.

## Recovered backup ("Backup found")

One copy was unusable; the other loaded. Continue normally, verify
your progress is where you expect, then **save once** to repair the
pair. This is the recovery path working as designed.

## Unreadable save ("Save unreadable")

The save files exist but cannot be read (I/O error or unreadable
contents). Do not clear RAM. Reconnect, try again, and restore from
your computer-side backup if it persists. The game fails closed: it
never loads bytes it could not verify.

## Failed save ("Save failed" / no *Saved* confirmation)

The write did not complete; the game reports failure rather than
lying. Do not power off mid-save. Free some RAM, retry the save, and
confirm you see *Saved*. Both copies alternate, so a retry repairs
the pair.

## Invalid or corrupt ending archive

The title shows `Endings n/a` when neither archive record verifies.
The archive only stores which endings you have seen — gameplay and
saves are unaffected. Restoring a backed-up `SFCETA`/`SFCETB` pair
recovers it; otherwise it re-records endings as you reach them.

## Unexpected program exit

The game contains guarded exits for invalid state (they return to
the calculator rather than corrupting anything). If it exits
repeatedly at the same spot, note the room/action and open an issue
(see [FINAL_RELEASE.md](FINAL_RELEASE.md) §15). A one-off exit after
a RAM clear or interrupted transfer is usually a missing library —
see above.

## Screen corruption

1. Exit the program (`CLEAR` at the title, or `ON` to interrupt).
2. Rerun — the game repaints both LCD pages from scratch at boot.
3. If corruption persists, rerun the **Engine test** from the title:
   it exercises input and rendering without touching saves.
4. Persistent corruption on every program suggests an OS or hardware
   problem, not this game — test another CE program.

## Build-toolchain failure (developers)

- The build needs CEdev **v13.0** with `ez80-clang` on `PATH`
  (`export PATH="$HOME/CEdev/bin:$PATH"`). See [BUILD.md](BUILD.md).
- `make test` needs only a host GCC with ASan/UBSan — no calculator,
  ROM or CEdev.
- If `make release` fails at the verify step, the binary was produced
  but failed its size/checksum assertions — read the message; it
  names the exact mismatch.
- Reproducing the release byte-for-byte requires the same CEdev
  revision the project pins (see BUILD.md); a different compiler
  build will produce different bytes even with identical source.
