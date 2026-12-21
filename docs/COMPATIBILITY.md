# SoulFallCE compatibility reference

This document states exactly what is claimed, what is not, and why.
No device or OS version beyond those listed here has been tested or
is promised.

## Supported configuration

| Item | Supported value | Basis |
| --- | --- | --- |
| Calculator | **TI-84 Plus CE** (eZ80, 320×240 colour LCD, physical keypad) | The only build target; ABI `_Static_assert(sizeof(int) == 3)` in `src/main.c` requires the CE eZ80 ABI |
| Operating system | **TI-OS 5.3.6.0022** | The documented target since 1.1; transfer, launch and (historically) emulator runs used this OS |
| Program format | Native `.8xp`, eZ80, name `SOULFALL` | Built by CEdev v13.0, verified by `tools/verify.py` |
| Runtime libraries | CE Programming **v15.0** AppVars: `LibLoad`, `GRAPHX`, `KEYPADC`, `FILEIOC` | Pinned by SHA-256 in `tools/package.py`; shipped in every player ZIP |
| Build environment (source builds) | Debian-like Linux, **CEdev v13.0** (pinned revision), host GCC for tests | [BUILD.md](BUILD.md) |

## Explicitly not supported

- **Monochrome TI-84 Plus / TI-84 Plus C SE / TI-83 family:** different
  CPU, display and OS — this program cannot run on them.
- **TI-OS 5.5 and later:** stock 5.5+ does not launch this native
  program directly. No workaround is claimed.
- **Other OS versions (5.3.0–5.3.5, 5.4, 5.5.x variations):**
  untested. The game uses no known version-specific OS feature beyond
  the standard FileIOC/GraphX stack, but "should work" is not a claim.
  If you try it, back up your saves first and report the exact OS
  version with any issue.
- **Non-TI hosts for gameplay:** there is no desktop build. The host
  tests exercise game logic against a fake GraphX — they are not a
  playable emulator.

## Runtime behaviour notes

- **No OS modification:** the game changes no OS settings, installs
  no shell and requires no Python app.
- **RAM vs Archive:** the program must be in RAM to run; the four
  libraries belong in Archive. Nothing is auto-archived.
- **Memory:** plan for ~60 KB free RAM after transfer. This is a
  conservative recommendation from the package contents, not a
  measured minimum.

## Save compatibility

Formats are frozen (see [SAVE_RELIABILITY.md](SAVE_RELIABILITY.md)):

| artefact | AppVars | record | format |
| --- | --- | --- | --- |
| Player checkpoint | `SFCEVA` / `SFCEVB` | 18 bytes (`Player` = 12 bytes) | 1 |
| Ending archive | `SFCETA` / `SFCETB` | 7 bytes | 1 |

- **Forward:** every checkpoint written by 1.0 through 16.6 loads
  unchanged in 16.6 (no byte of the format has ever changed).
- **Downgrade:** 16.6 writes the same bytes as 1.0-era saves for the
  checkpoint. The ending archive gained bits over time (bit 4 in 8.2,
  bit 5 in 11.2, bit 6 in 14.2, bit 7 in 13.2) — **older binaries
  reject archive records carrying bits they do not know** (one-way):
  copy the archive back to the older version before loading it there,
  or accept that the gallery re-records from that point.
- **Settings** (text speed, Tide mode) are runtime-only and reset to
  defaults (normal text, Standard) when the program exits. They are
  not saved and are not part of any format.

## One-way compatibility changes in project history

| Since | Change | Direction |
| --- | --- | --- |
| 8.2 | archive bit 4 (`REMEMBRANCE`) | older binaries reject newer records |
| 11.2 | archive bit 5 (`DAYBREAK`), mask `0x1f` → `0x3f` | older binaries reject newer records |
| 13.2 | progress bit 7 (`SHOAL_RESONANCE`) in the checkpoint | older binaries (pre-13.2) reject; 13.2+ reads all older records |
| 14.2 | archive bit 6 (`TIDELIGHT`), mask `0x3f` → `0x7f` | older binaries reject newer records |

Checkpoint *records* never changed size or layout — only progress
bits inside the existing 12-byte Player, gated so older validators
keep working.

## Historical (not current) performance claims

Millisecond timings in [GRAPHICS.md](GRAPHICS.md),
[MOVEMENT.md](MOVEMENT.md) and the [ENGINE.md](ENGINE.md) tables
were measured in a simulated 48 MHz CEmu core during phases 3–5 on
older builds. They are historical. The final release's measurements
are pixel counts and byte sizes (see [OPTIMISATION.md](OPTIMISATION.md)
and [RELEASE_AUDIT.md](RELEASE_AUDIT.md)); no current wall-clock
performance on real hardware is claimed.

## Hardware testing status

Physical-calculator and CEmu/ROM testing were **not performed** for
16.6 (no calculator, CEmu or TI-OS ROM was available in the release
environment, and ROMs are never downloaded). The four optional ROM-test
screen checksums remain marked UNVERIFIED in `autotest.json`. The
full checklist and status: [RELEASE_AUDIT.md](RELEASE_AUDIT.md).
