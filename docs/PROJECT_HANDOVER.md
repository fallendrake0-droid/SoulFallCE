# SoulFallCE project handover (after Phase 20)

This is the maintenance handover for the final release. It assumes
nothing about the reader's familiarity with the project. The project
is now **maintenance-only**: genuine bug fixes, compatibility fixes
and reliability corrections — no feature phases, no new content, no
arbitrary redesign.

## 1. Project structure

```
SoulFallCE/
├── VERSION                 # single line, e.g. "16.6" — the release version
├── Makefile                # entry points: release, debug, test, test-rom, version, release-check
├── autotest.json           # optional on-calculator ROM test sequence (needs your own ROM)
├── icon.png                # 16.5-era program icon (packed by convimg)
├── src/                    # the game (all C11, ~30 files)
├── tests/                  # host test suite + fake GraphX/FileIOC/keypad layers
│   ├── fakes/              # headers that shadow system/CE headers for host builds
│   ├── graphx.c            # fake GraphX: draws into a byte buffer, counts px/blits/swaps
│   ├── check.mk            # host build rules (ASan+UBSan), used by `make test`
│   └── test_{game,render,save,engine}.c
├── tools/
│   ├── ce.mk              # CEdev native build rules (release/debug/link/verify)
│   ├── verify.py           # .8xp format/checksum/version verification
│   ├── package.py          # player ZIP builder (pinned library hashes, fixed timestamps)
│   └── release_audit.py    # host-side release package audit (`make release-check`)
├── docs/                   # every report and guide (see RELEASE_AUDIT.md for the index)
├── licenses/               # NOTICE + GPL-3.0 + LGPL-3.0 + convbin licence
├── release/                # every historical player ZIP (never delete), the final
│                           # manifest .json and the .zip.sha256 sidecar
├── bin/                    # build output (git-ignored): SOULFALLCE.8xp, .map, debug/
└── CHANGELOG.md            # version history from real commits
```

## 2. Architecture

One native program, one thread, one loop. There is no RTOS, no heap
and no dynamic allocation.

- **`main.c`** — eZ80 ABI and FPS static asserts; calls
  `engine_init` → `engine_run` → `engine_shutdown`.
- **`engine.c`** — the frame loop: `input_scan` → `game_step` →
  `render` (only when `redraw != STILL`) → `timing_finish`. One game
  tick per iteration; **never** add a catch-up loop.
- **`input.c`** — one KeypadC scan per tick; four bytes of held +
  changed bits over nine keys; edge semantics for press/release.
  Launch holds are sampled but never select menu items.
- **`timing.c`** — 32,768 Hz crystal clock, integer interval plus a
  fractional carry accumulator (no per-frame division), a bounded
  16,384-poll wait, 32-bit wrap confirmation (torn second reads),
  and "drop the debt, never catch up". Default 30 Hz (`SF_FPS`),
  `make FPS=25` for 20–30.
- **`game.c`** — the state machine (`BOOT, TITLE, FIELD, TALK,
  PAUSED, OPTIONS, CREDITS, ATLAS, JOURNAL, GALLERY, ENDING,
  COMMAND/ACT/ITEM/MERCY, STRIKE, RESPONSE, DODGE, FALLEN, TEST,
  EXIT`) and `game_step` dispatch. All scene transitions go through
  `screen()`/`battle_start()` helpers — keep it that way.
- **`world.c`** — the eight-room table (`rooms[]`: exits, stamps,
  themes), movement/collision (`world_step`, `can_stand`), the atlas
  data, `nearby()`/`nearest()` interaction targeting, `objective()`
  and `glint()`.
- **`battle.c` / `enemies.c` / `soul.c`** — encounter state
  (trust rotation `attacks[id][(turn+trust) % 3]`, HP/trust tables),
  the six keepers' ACT orders, and the soul-dodge mini-game (seven
  `Pattern`s, spawn-fairness guard in `spawn()` — shots may never
  appear inside the 10×10 soul box).
- **`dialogue.c`** — paged text with width limits (≤30 chars,
  ≤249 px per line), portrait selection and the letter/echo story
  branches.
- **`render.c`** — the two-page GraphX renderer: a pending-state
  machine (CLEAN/SCREEN/WALK/PROMPT/PANEL/LOWER/HIT/STATS/KEEP_ROOM/
  INTERRUPTED) that decides, per frame, whether to draw nothing, a
  patch region, a box region or a full screen, and whether the hidden
  page needs a copy first. `compare()` in the tests proves every
  sampled incremental frame byte-identical to a cold repaint.
- **`field.c` / `ui.c` / `arena.c` / `art.c`** — field drawing
  (ground fill covers only the walkable floor — see
  [OPTIMISATION.md](OPTIMISATION.md)), all menus/screens, battle
  screens, and sprite/scene art data.
- **`save.c`** — checkpoint: two alternating AppVars `SFCEVA/B`,
  18-byte records (`'S','F',format,seq,payload[12],crc16`), newest +
  verified older copy, statuses `MISSING/READY/RECOVERED/DAMAGED/
  IO_ERROR`, `save_usable()` is the only gate to "there is a Player
  here", writes fail closed before touching a byte.
- **`archive.c`** — ending archive: two AppVars `SFCETA/B`, 7-byte
  records, mask `0x7f`, independent of the checkpoint; ambiguity
  rules: equal sequence → B wins, distance 128 → A wins, otherwise
  modular-256 order.
- **`game.h` `Game` struct** — everything mutable lives in one
  global `game` (plus `history[2]` render pages). The `Player` is
  12 bytes and is frozen.

## 3. Hardware and toolchain

- Target: TI-84 Plus CE, TI-OS 5.3.6.0022, eZ80, 320×240.
- Compiler: **CEdev v13.0**, pinned upstream revision
  `2ff86f9806e3fd1cb2d376a2d79a683ffb68f867` (clang binary sha256
  `48be1659420d93b7acd92a6b2b9db731029a149b89be164ba1908f4115b43415`).
  Build flags (`-Oz`, no sibling calls) live in `tools/ce.mk` — do
  not change them without size **and** stack-frame evidence.
- Runtime libraries: CE v15.0 `libload/graphx/keypadc/fileioc`, pinned
  by hash in `tools/package.py`.
- Compression: ZX0 (via CEdev's convbin/`zx0` step) for the release
  `.8xp`; debug stays uncompressed.

## 4. Building (tested commands)

```bash
git clone https://github.com/Mortort/CEdev.git "$HOME/CEdev"
cd "$HOME/CEdev" && git checkout 2ff86f9806e3fd1cb2d376a2d79a683ffb68f867
export PATH="$HOME/CEdev/bin:$PATH"

cd SoulFallCE
make test        # host suite only: needs gcc, ASan, UBSan — no CEdev, no ROM
make release     # bin/SOULFALLCE.8xp + verify.py (size/checksum/version)
make debug       # bin/debug/SOULFALLCE.8xp + verify.py --debug
make release-check  # full host-side release package audit (no ROM needed)
```

## 5. Testing

- **`make test`** — one GCC binary with `-fsanitize=address,undefined
  -fno-sanitize-recover=all`; 100 groups (76 logic + 24 render),
  2,922 cold paints. Each group prints `ok:` only after its asserts
  run; a failed assert aborts the binary (non-zero exit).
- **Renderer equality** — `compare()` in `tests/test_render.c`
  replays every recorded frame as a cold repaint, `memcmp`s it against
  the incremental page, and asserts the LCD has no zero (unpainted)
  bytes. Any renderer change that loses coverage fails here first.
- **Fault injection** — `tests/test_save.c`'s fake FileIOC supports
  per-slot, per-operation faults; `harness_selftest()` proves each
  fault actually fires before the matrix tests rely on it.
- **Static analysis** — `gcc -fanalyzer -O1/-O2` over the 16
  host-compilable translation units (32 runs, 0 warnings expected);
  `src/main.c` cannot be analyzed on the host (ABI assert).
- **ROM test (optional, never required)** — `make test-rom` with
  `AUTOTESTER_ROM` pointing at the user's own TI-84 Plus CE dump and
  `AUTOTESTER_LIBS_DIR` at the extracted CE libraries. Four screen
  hashes in `autotest.json` (`paused`, `map`, `mapBack`, `saveRow`)
  are **UNVERIFIED placeholders** — recapture them only from a real
  ROM run; never guess them.

## 6. Save formats (frozen)

```
Checkpoint:  SFCEVA / SFCEVB, 18-byte records, format byte = 1
  [0..1]='S','F'  [2]=format(1)  [3]=sequence  [4..15]=Player(12)  [16..17]=CRC16
Player (12 B): room,x,y,hp,... — see save.h; SAVE_VERSION/format = 1
Archive:     SFCETA / SFCETB, 7-byte records, format = 1, mask = 0x7f
  [0..1]='S','E'  [2]=format  [3]=sequence  [4]=mask  [5..6]=CRC16
```

Rules that must never break: `MISSING` ≠ `DAMAGED`; uncertain reads
are `IO_ERROR`; `save_usable()` gates every decode; Continue only
loads verified state; the archive never writes the Player; equal
archive sequences → B wins, distance 128 → A wins. Any change here is
a **release-blocking** decision requiring the Phase 18 matrix in
`tests/test_save.c` to stay green.

## 7. Releasing

1. Bump `VERSION` (one line). Update `docs/INSTALL.txt` line 1,
   `docs/BUILD.md` title + commands, `README.md` download row, and
   version references in `docs/ENGINE.md` — keep historical rows.
2. `make clean && make test && make release && make debug` — sizes
   must stay within hard caps (release ≤ 31,200 B, debug ≤ 59,500 B,
   `.bss` ≤ 400 B, max frame ≤ 52 B; prefer the published figures).
3. `python3 tools/package.py <clibs> release/SoulFallCE-<v>.zip`
   (extract `libraries/` from the previous ZIP if needed). Build it
   **three times** — outputs must be byte-identical.
4. Generate `release/SoulFallCE-<v>.zip.sha256` and
   `release/SoulFallCE-<v>.json` (manifest) with the real hashes.
5. `make release-check` — validates version consistency, ZIP
   members, checksums, manifest, docs links and rejects ROMs/saves.
6. Extract the ZIP to a clean directory, `make release` inside it —
   the `.8xp` must be byte-identical; `sha256sum -c SHA256SUMS`.
7. Verify every historical `release/*.zip` still passes its own
   `SHA256SUMS` (never overwrite or delete them).
8. Update `docs/RELEASE_NOTES.md`, `docs/RELEASE_AUDIT.md`, the
   changelog entry, then commit once, push the arena branch only,
   tag `v<version>` (never move an existing tag), and attach the ZIP
   + sidecar to a GitHub release if permissions allow.
9. Attempt the repository About description PATCH **once**; record
   403 without retrying if that is what happens.

## 8. Diagnosing a bug

1. Reproduce it on the host first: `make test` groups are the
   fastest oracle; the fake layers make state fully deterministic.
2. Renderer problem → run the render groups; they pinpoint the first
   differing pixel (x, y, which byte).
3. Save problem → `tests/test_save.c` fault matrix; add the failing
   path there before touching `save.c`.
4. Gameplay problem → find the owning table (`world.c` rooms,
   `enemies.c` stats, `soul.c` patterns, `game.c` endings) and the
   group that already pins it; extend that group.
5. Every fix = smallest safe change + regression test + full suite
   re-run + a line in the changelog.

## 9. Checking memory after a change

```bash
make release
grep -E '^\.(text|rodata|bss)' bin/SOULFALL.map   # .bss must stay ≤ 0x190 (400)
cat obj/src/*.su | awk -F'\t' '$2+0>0 {print $2,$1}' | sort -rn | head  # max frame ≤ 52
stat -c%s bin/SOULFALLCE.8xp                      # ≤ 31,200
```

Debug has very little headroom; never add debug-only buffers, tables
or `printf`.

## 10. Known limitations (inherited by maintenance)

- No physical-calculator or CEmu/ROM test has been run since 4.2;
  the final release was verified host-side only.
- Four `autotest.json` CRCs are UNVERIFIED placeholders by design.
- Historical millisecond timings (phases 3–5) are simulated-CEMu
  measurements, not current claims.
- `gh`-based repository description updates return 403 for the
  available integration (attempted once per release, recorded).

## 11. Maintenance policy

After Phase 20: **no further planned phases, no new content, no
redesigns.** Accept: genuine defects, compatibility breaks,
security/reliability issues. Reject: feature requests that change
gameplay, save formats, balance or art. Preserve save compatibility
indefinitely; keep the suite green; keep releases reproducible.
