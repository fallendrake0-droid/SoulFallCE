# SoulFallCE changelog

All dates are the actual commit dates in this repository. The project
history lives on `arena/f376d9c7-soulfallce`; `main` holds only the
initial import. Version numbers follow the repository's own progression
(1.1 → 2.1 → 3.1 → 3.2 → 4.2 → … → 16.6).

## 16.6 — final release (Phase 20)

Release engineering only, no gameplay change: complete quality audit
against the source and the full 100-group suite, documentation set
completed (`FINAL_RELEASE`, `RELEASE_NOTES`, `RELEASE_AUDIT`,
`TROUBLESHOOTING`, `COMPATIBILITY`, `PROJECT_HANDOVER`, this
changelog), README restructured around installation and play, stale
present-tense claims corrected, machine-readable release manifest and
SHA-256 sidecar added, `tools/release_audit.py` + `make release-check`
added, packaging reproducibility re-proven (three identical ZIPs,
extract-and-rebuild byte-identical). Save formats, gameplay and
balance untouched.

## 16.5 — optimisation and hardware readiness (Phase 19, `72579fa`)

Profile-first optimisation: a host pixel-count harness found the field
ground fill painting 31,656 pixels per cold room that the rim, HUD and
footer immediately covered; `ground()` now fills only the walkable
floor (Wreck Beach 115,368 → 83,712 pixels per full repaint, output
byte-identical). Rejected candidates documented with evidence. All 100
groups revalidated, budgets held, `autotest.json` placeholder CRCs
marked UNVERIFIED and the map description corrected to eight nodes.

## 16.4 — save and archive reliability (Phase 18, `f5212e1`)

Audit of both storage writers: uncertain reads became `IO_ERROR`
(never a false `DAMAGED`), write paths fail closed before touching a
byte, the fake-FileIOC harness gained deterministic per-slot
fault injection with a proving selftest, and twelve new groups cover
every I/O failure path, torn writes, serial matrices, all 256 values
of every Player field against pinned story rules and
crash-between-operations restart recovery. No format change.

## 16.3 — world and story enhancement (Phase 17, `23a402a`)

Context-aware signs reading the Player as the single source of truth,
one follow-up line per spared Keeper and a stone line per defeated
one, Fen's later harbour reaction, an objective that first points at
the undelivered letter, and six room glints derived from existing
state. Nine new groups; no save bytes added.

## 15.3 — combat improvement (Phase 16, `0550c45`)

Spawn-fairness guard (no shot may spawn inside the soul's collision
box), trust-rotated attack sequencing so each ACT reshuffles the
three-attack cycle, and the strike stripe aligned exactly to the
perfect FIGHT window. Nine new groups pin the published tables for
all difficulty/charm combinations.

## 14.3 — full gameplay audit (Phase 15, `457afc7`)

Every system audited against source and harness; two confirmed
defects fixed (Bell Crown's east landing named the wrong Keeper;
prompt/interaction helpers now fail safe on sealed exits, unknown
rooms, keeper-less rooms, stray boards, out-of-range chests and a
stray Tide Bell). 70 groups.

## 14.2 — TIDELIGHT, the seventh ending (Phase 14, `3a88a48`)

The seventh ending at the Tide Bell when Daybreak's five conditions
also hold with Morrow spared and the Glass Song found; pure
`tidelight_ready()` helper behind **Stay → TIDELIGHT → DAYBREAK**
priority; archive mask `0x7f`; seven-row gallery; `Endings n/7`.

## 13.2 — Glass Song (Phase 13, `2d59445`)

Three Tideglass stations in Glass Shoal sung in order for a permanent
progress bit 7 and +2 maximum HP; transient sequence counter (never
saved); wrong order scatters with a clear message.

## 12.2 — Glass Shoal and Morrow (Phase 12, `b4e6c6e`)

The optional eighth room beyond Bell Crown behind the shared Vesper
gate, the optional sixth Keeper Morrow (two ACTs, retreat, defeat and
a three-step peaceful route), `STORY_KEEPERS`/`ALL_KEEPERS` masks,
the eight-node map and the six-row keeper journal. Older endings can
never require Morrow.

## 11.2 — DAYBREAK (Phase 11, `f2a9235`)

The sixth ending behind five simultaneous preconditions (every
Keeper spared, three Echoes, four caches, Pip's letter delivered,
chimes at three) checked by one pure helper; archive mask `0x3f`;
sixth gallery row.

## 10.2 — Tideglass (Phase 10, `461f42a`)

The fourth charm: +1 FIGHT, −1 incoming damage, unlocked only after
all three memory Echoes; charm cycle, Journal name and save
validation.

## 9.2 — three Tide difficulty modes (Phase 9, `7d09c7b`)

Standard (original baseline), Gentle (less damage, longer guard) and
Tempest (+1 shot speed, 20-tick guard, +1 incoming power) on the
existing Options row; settings survive New Game, default to Standard
on restart.

## 8.2 — three echoes and the fifth ending (Phase 8, `f0a78d5`)

Three hidden memory fragments, the `REMEMBRANCE` ending (id 4),
archive bit 4 and the Echoes journal block.

## 7.2 — Field Journal (Phase 7, `7dea154`)

Read-only progress journal on the pause → map route: letter, chimes,
caches, Echoes, charms, pack and Keeper rows straight from the live
Player.

## 6.2 — ending archive (Phase 6, `f638e60`, `c8bda22`)

`SFCETA`/`SFCETB` seven-byte records remembering which endings were
seen, CRC-verified and independent of the checkpoint; six-row title
with the Endings gallery.

## 5.2 — world map (Phase 5, `45bda64`)

In-game `ATLAS`: six-row field pause menu, node/connection rendering
with live locks and Keeper lights.

## 4.2 — directional player (Phase 4, `bc6d7e0`)

Facing, four-direction walk cycle and controlled diagonal pacing;
pixel-identical to 3.2 apart from the sprite box and version text.

## 3.2 — renderer optimisation (Phase 3, `6782586`)

Only uncovered pixels are redrawn, both GraphX pages are reused per
scene and the LCD copy is deferred; full rooms fell from 65.7 ms to
19.9 ms mean in the simulated CEmu core (historical measurement).

## 3.1 — pausable engine diagnostics (Phase 2, `b18c360`)

Engine test screen with its own pause/resume path and a ninth
physical control.

## 2.1 — guarded CE frame loop (Phase 2, `c7e4223`, `c9c1ec8`, `3941624`)

Input → update → render-if-dirty → timing loop with keypad edges,
torn-clock-wrap rejection, unsafe resume/leave input rejection, and
the first packaged release with runtime documentation.

## 1.1 — preserved release (Phase 1, `7c4b172`)

The restored original SoulFallCE tree with verified transfer file
name and test targets; the base every later phase built on.

## 1.0 — original

The starting adventure this repository preserves.
