# SoulFallCE 16.6 — final release audit

This report records what was actually checked for the final release,
with real evidence, and what could not be checked. It is the
acceptance record for Phase 20. Related reports:
[RELEASE_NOTES.md](RELEASE_NOTES.md) (players),
[OPTIMISATION.md](OPTIMISATION.md) (performance),
[SAVE_RELIABILITY.md](SAVE_RELIABILITY.md) (storage),
[PROJECT_HANDOVER.md](PROJECT_HANDOVER.md) (maintenance).

## 1. Starting point

The repository was re-fetched and verified before any work: local
metadata was stale (sandbox recreation) while the working files were
current. Every file on disk hash-matched commit `72579fa` (106/106,
0 mismatches); recovery used `git update-ref` + `git reset --mixed`
(never `--hard`). Backups (bundle, full tar, diff and untracked
lists) were taken first. Remote `main` (`32bc39c`) was untouched
throughout. The Phase 19 baseline was reproduced from clean before
any edit: release 30,569 B / debug 59,477 B, 100 groups, 2,922 cold
paints, `.bss` 384 B, max frame 52 B, 0 warnings.

## 2. Gameplay audit (against source and the existing suite)

Source enums and tables were re-read directly: 8 rooms
(`enum RoomId`), 6 keepers (`enum Keeper`, Morrow optional via
`STORY_KEEPERS` vs `ALL_KEEPERS`), 7 endings (`enum Ending` +
`ENDING_COUNT`), 7 attack patterns (`enum Pattern`), 4 charms
(`enum Charm`), 3 Tide modes (`GENTLE`/`TEMPEST` with guard ticks
45/20/30), 4 caches / 3 echoes / 3 chimes in the world tables.
The Phase 16 fixes are present in source: spawn fairness
(`soul.c` — no shot inside the soul's 10×10 box), trust rotation
(`soul_begin` — `attacks[id][(turn + trust) % 3]`) and the strike
stripe covering the whole perfect window (`battle.c`). The eight-node
atlas (`atlas_nodes[ROOM_COUNT]` static assert), objective matrix,
sign/follow-up/glint tables and all dialogue width limits are pinned
by the Phase 12–17 test groups.

All of the above behaviour is exercised by the existing 100 groups —
world routes and reciprocity, movement/facing/diagonals, keeper
identities and follow-ups, all seven patterns in all three
difficulties (including no-hit routes), charm unlock/cycle/combat/
save rules, dialogue paging and limits, collectible one-time
grants, Glass Song order/reset/reward, the seven-ending priority
matrix, map and journal rendering, and cold-vs-incremental equality
for every sampled screen. **No gameplay, balance, dialogue, art or
content change was made in Phase 20.**

## 3. Storage and save-format audit

The frozen formats were re-verified in source and by tests:
`Player` = 12 bytes (`_Static_assert` in `save.c`), checkpoint
record = 18 bytes with format byte 1, AppVars `SFCEVA`/`SFCEVB`;
archive record = 7 bytes, format 1, mask `0x7f`
(`ARCHIVE_VALID_MASK`), AppVars `SFCETA`/`SFCETB`. The complete
Phase 18 fault-injection suite passed again: `harness_selftest`
proves every injected fault fires, then the four-slot open/read/
size/close matrix, torn-write and serial matrices for both files,
all 256 values of every Player field against pinned story rules,
crash-between-operations restart recovery, output-pointer contracts
and checkpoint/archive independence. Status semantics (`MISSING` ≠
`DAMAGED`, `IO_ERROR` never claimed as `MISSING`, `RECOVERED`
usable, Continue only on verified state) are asserted in
`tests/test_save.c`. No format change in 16.6.

## 4. Code and harness audit

- All 31 source files inspected for bounds, enum validity, signed/
  arithmetic hazards, uninitialised state, page-history errors,
  unbounded loops and recursion: no `TODO`/`FIXME`/`HACK`, no debug
  I/O in `src/`, no `while(1)`/`for(;;)`, no recursion, no dynamic
  allocation. Static analysis (below) covers the rest.
- Test harness integrity: `compare()` fails on the first differing
  byte **and** on any unpainted (zero) LCD byte; the fault harness
  self-proves before use; each group prints `ok:` only after its
  asserts run (a failed assert aborts with non-zero exit). No group
  was weakened, skipped or removed — 100 in, 100 out.
- Compiler: `-fanalyzer` at `-O1` and `-O2` over the 16
  host-compilable translation units — **32/32 runs, 0 warnings**
  (`main.c` remains un-analysable on the host by design: eZ80 ABI
  assert).

## 5. Visual audit

The cold-vs-incremental renderer comparison is the visual oracle:
every one of the 2,922 cold paints must be byte-identical to the
incremental page, with no unpainted pixel anywhere — covering title,
credits, all eight room themes, all six portraits, player sprites,
water and Glass Shoal, stations, doors, signs, chests, HUD,
dialogue boxes, pause/options/map/journal/gallery, battle screens,
all seven attack screens, strike bar and every ending screen. All
passed. **No hardware or emulator screenshot was taken or
fabricated**; images in `docs/images/` are the historical captures
already in the repository, whose captions were reviewed for accuracy.

## 6. Tests, builds and budgets

| Check | Evidence |
| --- | --- |
| `make clean && make test` | 100 groups (76 logic + 24 render), 2,922 cold paints, ASan + UBSan clean, exit 0 |
| `make release` | 30,569 B, `[verified] SoulFallCE 16.6`, 0 warnings |
| `make debug` | 59,477 B, `[verified]`, 0 warnings |
| `python3 tools/verify.py` (+ `--debug`) | both pass |
| Sections | `.text 0x965F`, `.rodata 0x4A4B`, `.bss 0x180` (384 B ≤ 400) |
| Stack frames | max 52 B (`save_write`), 57 frames > 0 (≤ 52) |
| Size caps | release 30,569 ≤ 31,200; debug 59,477 ≤ 59,500 |
| Binary SHA-256 | release `70d28bafa3aae879be017d56a48ea10e84fcdac03465ea1b1d21a1879e0b1aa3`; debug `ca15ab7a020bd3c69b0187dd106920b16e889e819c35b81090ed6f195b0879d4` |

Phase 20 made **no source-code change**: sizes are identical to the
Phase 19 figures (only the embedded version string changed, same
length, so bytes changed but sizes did not).

## 7. Documentation and packaging audit

- All 270+ relative links across README, CHANGELOG and `docs/`
  resolve (checked programmatically).
- Stale present-tense claims fixed: the README paragraph that offered
  the 16.3 ZIP as current now presents 16.6 (history preserved), the
  `make version` comment (was 12.2), the Endings gallery row count
  (seven since 14.2), JOURNAL.md's "six endings", BUILD.md/ENGINE.md
  version headers, and the ENGINE.md historical-timing label.
- New documentation: `FINAL_RELEASE.md`, `RELEASE_NOTES.md`,
  `RELEASE_AUDIT.md`, `TROUBLESHOOTING.md`, `COMPATIBILITY.md`,
  `PROJECT_HANDOVER.md`, `CHANGELOG.md` (real commits, real dates).
- Packaging: `tools/package.py` now ships the complete doc set plus
  the changelog, and publishes `SoulFallCE-16.6.zip.sha256` and the
  machine-readable manifest `SoulFallCE-16.6.json` (all values
  measured from bytes, none guessed).
- `make release-check` runs `tools/release_audit.py`: version
  consistency across six surfaces, artifact existence, ZIP integrity
  and duplicate-path rejection, required members, internal
  `SHA256SUMS`, pinned library hashes, sidecar and manifest
  agreement, embedded program version, doc-link resolution, ROM/save
  rejection, UNVERIFIED placeholder marking and hardware-status
  honesty. It is host-only and never needs a ROM.

## 8. Hardware and emulator status — NOT TESTED

Environment at release time: `AUTOTESTER_ROM` unset,
`AUTOTESTER_LIBS_DIR` unset, no CEmu, no `lsusb`, no calculator.
Therefore **not performed**: physical calculator launch/keypad/timing,
USB transfer, VAT/flash behaviour, `make test-rom`, any CEmu run.
The four `autotest.json` placeholder CRCs (`paused`, `map`, `mapBack`,
`saveRow`) remain `00000000` and are explicitly marked UNVERIFIED —
not guessed, not derived, not deleted. The manual hardware checklist
for a future pass is in [OPTIMISATION.md](OPTIMISATION.md) §
Hardware-readiness audit.

## 9. Reproducibility (all performed, all passed)

- **Two independent clean builds** (`make clean` → release + debug,
  twice from scratch): byte-identical outputs both times — release
  `70d28baf…b1aa3` (30,569 B), debug `ca15ab7a…0879d4` (59,477 B),
  0 warnings in all four logs.
- **Three package builds** from identical inputs produced a
  byte-identical `SoulFallCE-16.6.zip` on every run (fixed ZIP
  timestamps and permissions in `tools/package.py`); the resulting
  SHA-256 is published in `SoulFallCE-16.6.zip.sha256` beside the
  ZIP and in the manifest — this report does not quote it because
  this report is inside the package.
- **Extract-and-rebuild:** unzipping the final package into a clean
  directory, running `sha256sum -c SHA256SUMS` (5/5 OK) and building
  the release from the included `source/` with the pinned CEdev
  v13.0 reproduced the packaged `.8xp` **byte for byte**
  (`70d28baf…b1aa3`).
- **Sidecar:** a copied ZIP re-verified against
  `SoulFallCE-16.6.zip.sha256`.
- **All 22 release archives** (1.0 through 16.6) pass their own
  internal `SHA256SUMS`; none were modified or deleted.
- The audit tool itself (`make release-check`) passed **33/33
  checks** on the final package.

## 10. Release approval

**Approved** as the final release of SoulFallCE, conditional only on
the checks recorded above having passed in the final run — which
they did: see `make release-check` output in the delivery report.
All hard budgets met, full suite green, package self-contained and
reproducible, hardware limitations stated honestly. The project
enters maintenance-only status; see
[PROJECT_HANDOVER.md](PROJECT_HANDOVER.md) §11 for the policy.
