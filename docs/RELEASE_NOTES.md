# SoulFallCE 16.6 — final release notes

**SoulFallCE: The Tide Bell** — an original, Undertale-inspired
role-playing game for the **TI-84 Plus CE** (TI-OS 5.3.6.0022). This
is the final planned release: the game is complete and enters
maintenance-only status.

## What's in this release

- **The full game:** eight rooms, six keepers (Morrow optional),
  seven endings with a priority-respecting final choice, seven attack
  patterns, three Tide difficulty modes, four charms, the Glass Song
  puzzle, the ending archive, the world map, the Field Journal and
  the Engine test — everything from 16.5, unchanged in gameplay.
- **Version 16.6 itself adds no gameplay changes.** It is the
  release-engineering edition: a complete audit of every system
  against the source and the full test suite, a unified
  documentation set, a machine-readable release manifest, published
  checksums, and proven reproducible packaging.

## Verification (host-side)

| Check | Result |
| --- | --- |
| Test suite (ASan + UBSan) | 100 groups, 2,922 cold paints, all passing |
| GCC `-fanalyzer` `-O1` + `-O2` | 32/32 runs, 0 warnings |
| Native release build | verified (format, checksum, payload), 0 warnings |
| Native debug build | verified, 0 warnings |
| Release binary | 30,569 bytes, SHA-256 `70d28bafa3aae879be017d56a48ea10e84fcdac03465ea1b1d21a1879e0b1aa3` |
| Debug binary | 59,477 bytes, SHA-256 `ca15ab7a020bd3c69b0187dd106920b16e889e819c35b81090ed6f195b0879d4` |
| Writable static data | 384 bytes (limit 400) |
| Largest stack frame | 52 bytes (`save_write`) |
| Reproducible packaging | three package builds byte-identical; extract-and-rebuild reproduces the release binary byte-for-byte |

**Package checksum:** the SHA-256 of `SoulFallCE-16.6.zip` is
published in `SoulFallCE-16.6.zip.sha256` beside the ZIP (and in the
GitHub release, if attached). Inside the ZIP, `SHA256SUMS` covers the
program and the four libraries. The full manifest is
`SoulFallCE-16.6.json`.

## Hardware testing status

**Not performed.** No physical calculator, CEmu instance or TI-OS ROM
was available in the release environment (and ROMs are never
downloaded). Everything above was verified on the host. Four optional
on-calculator screen checksums in `autotest.json` remain marked
UNVERIFIED by design. The full checklist for a future hardware pass
is in [RELEASE_AUDIT.md](RELEASE_AUDIT.md).

## Compatibility

- **Runs on:** TI-84 Plus CE, TI-OS 5.3.6.0022 (see
  [COMPATIBILITY.md](COMPATIBILITY.md) for exactly what is and is not
  claimed).
- **Saves:** checkpoint format 1 (`SFCEVA`/`SFCEVB`, 18-byte records)
  and ending archive format 1 (`SFCETA`/`SFCETB`, 7-byte records) are
  frozen — every save from 1.0 through 16.6 loads unchanged.
- **Downgrade:** older binaries reject archive records carrying
  ending bits they don't know (one-way, since 8.2/11.2/13.2/14.2).
- **Settings** (text speed, Tide mode) are runtime-only and reset to
  defaults each launch.

## Installation (short version)

1. Extract the ZIP; back up your calculator first.
2. Send the four files in `libraries/` to **Archive**.
3. Send `SOULFALLCE.8xp` to **RAM** (it appears as `SOULFALL`).
4. `PRGM` → `SOULFALL` → `ENTER` twice.

Full instructions: [INSTALL.txt](INSTALL.txt) and the
[final release guide](FINAL_RELEASE.md). Troubleshooting:
[TROUBLESHOOTING.md](TROUBLESHOOTING.md).

## Save precautions

- There is **one manual checkpoint, no autosave** (`CLEAR` → Save).
- Back up all four AppVars (`SFCEVA`, `SFCEVB`, `SFCETA`, `SFCETB`)
  before any RAM clear — see [FINAL_RELEASE.md](FINAL_RELEASE.md)
  §10.
- Never delete a save to "fix" something; restore from backup
  instead.

## Getting the full story

The complete feature set, controls, systems and spoiler-light story
overview: [FINAL_RELEASE.md](FINAL_RELEASE.md). The version history:
[CHANGELOG.md](../CHANGELOG.md). Technical documentation index:
[FINAL_RELEASE.md](FINAL_RELEASE.md) §13.
