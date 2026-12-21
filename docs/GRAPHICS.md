# SoulFallCE 4.2 — Advanced graphics renderer, scene optimisation, directional player rendering and pixel-perfect performance

**Target:** TI-84 Plus CE, eZ80, TI-OS 5.3.6.0022, 320×240 colour LCD and physical keypad. [Build and test](BUILD.md) · [Engine and runtime](ENGINE.md) · [Install](INSTALL.txt) · [README](../README.md)

**Result (Phase 3, historical):** a **23,110-byte release** (3.1: 21,312 bytes) that redrew a full room in **19.864 ms mean instead of 65.713 ms** in the simulated 48 MHz CEmu core — a 70% reduction. These millisecond figures describe that older build on a simulator and were never re-measured for later versions; current measurements are pixel counts in [OPTIMISATION.md](OPTIMISATION.md). Every sampled frame's live state and visible pixels still match 3.1 exactly, except the deliberately retagged version text (196 pixels). No physical device and no TI-OS ROM were available: all native numbers below are simulated-OS measurements, not hardware timing guarantees.

**Phase 4 (4.2)** added the directional hero: seven new16×16 frames, a walk cycle driven by movement only, and facing that turns toward movement and interaction targets. The renderer itself is unchanged; the new work costs about **0.025 ms** of extra render time per warm field frame (stride frames draw roughly7% more opaque pixels) and holds the 30 Hz step at 33.333 ms mean. Full rules, sprite list and measurements are in the [movement report](MOVEMENT.md).

## Scope and method

This phase audited and measured before it changed anything.

- **Baseline.** Commit `b18c360` was retagged 3.2 (identical artwork, behaviour and saves; only the version pixels differ) and replayed through the same harness: the four complete routes — CHORUS, SILENCE, ECHO and NIGHT WATCH (15,958 story steps including 15 setup steps each) — plus demo, retry, survey, shifts and bruise: **16,667 sampled visible frames** in total.
- **Harness.** A CEdev v13 copy whose GraphX wrappers record eZ80 cycles per call entry/return, page swaps, blit byte counts and a palette CRC; a forked `orig.c` build of the same tree produces the baseline side of every comparison. The emulator is the CEmu core with simulated OS calls at 48 MHz with LCD DMA. The harness lives outside this repository; the shipped checks are `make test`, `tools/verify.py` and `autotest.json`.
- **Strict pixel verification.** After every sampled step the visible page is compared against the 3.1 reference: full 76,800-byte page, palette CRC, live game state and input trace. The only allowed differences are the version pixels on the title and credits.
- **Artwork guarantee.** [pip](images/pip.png), [bellwood](images/bellwood.png) and [lamplow](images/lamplow.png) were reproduced byte-for-byte from the new build onto their original screenshot paths before the change set was frozen; the [title](images/title.png) shows only the `3.1 → 3.2` retag. The remaining captures below are new 3.2 screenshots.
- **Host tests.** 21 groups run under AddressSanitizer and UndefinedBehaviorSanitizer, including a software-page renderer suite in `tests/test_render.c` that checks damage tracking, draw order, NoClip bounds, the original palette, all 18 decoded in-image sprites, both arena actor sprites at their exact pixels, and **2,195 cold paints compared against incremental draws**.

## What changed

1. **Only uncovered pixels.** A full room redraw paints the frame rim, exposed strips and the walker patch first, then only the pixels it actually owns; battle portraits, the HUD and command panels, menus and text pages reuse the hidden page; instant (EMPTY) overlays reuse pages; and the whole-page LCD copy is deferred until a draw genuinely needs the other page. On a full field draw this took the filled area from **236,743 to 80,919 pixels**, the page copy from **76,800 to 0 bytes**, and the GraphX call count from **416 to 283**.
2. **Per-page history.** Each page remembers its trail/strike overlay, text pen, menu rows and interrupted title/text page, so a page swap can return to a still-valid page instead of repainting it. Battle panels share a portrait only across consecutive live frames — a pause, retry, defeat or new encounter always starts from a fresh backdrop.
3. **Artwork and data.** HOME and LIGHT are pre-doubled tiles, terrain and arena actors use RLET sprites, the sky, beacon and logo are trimmed to their painted extent, terrain lines use GraphX, shot patches are dense, and byte-pair macros replaced nibble arithmetic. The save codec carries layout assertions, and `-fno-optimize-sibling-calls` (raw 41,397 → 41,232 bytes on a dialogue snapshot) is now a standing flag.
4. **Corrections found by the pixel diffs.** The second dialogue choice's cursor is always dirty (a hidden cursor row could miss its first repaint), the EMPTY inspection box keeps its original row (y 23/133) so a walk across y=80 repairs correctly, the HAZE beacon edge is a two-pixel `gfx_VertLine_NoClip`, and the PEACH cloud no longer enters the menu. None of these change artwork or behaviour — they restore it.

## Measurements

All times are milliseconds measured in the instrumented CEmu core; a "missed frame" is a render pass that exceeded one 33.3 ms frame budget.

### CHORUS route, redraw classes (render time, mean/max)

| Class | n | 3.1 | 3.2 | Missed frames |
| --- | ---: | ---: | ---: | ---: |
| All full redraws | 138 | 47.368 / 86.579 | **19.902 / 44.338** | 97 → 4 |
| Full room (FIELD) | 42 | 65.713 / 78.048 | **19.864 / 31.544** | 42 → **0** |
| Room doors | 8 | 65.452 / 68.065 | 29.026 / 31.544 | 8 → 0 |
| Dialogue full | 33 | 32.884 / 86.579 | 21.078 / 44.338 | 9 → 1 |
| Choice box | 31 | 29.507 / 41.587 | **20.392 / 29.006** | 7 → 0 |
| Command full | 17 | 53.247 / 61.373 | 23.661 / 30.762 | 17 → 0 |
| ACT full | 12 | 22.393 / 24.501 | 13.674 / 17.298 | 0 → 0 |
| Reply full | 17 | 46.550 / 48.416 | 15.829 / 17.303 | 17 → 0 |
| Dodge full | 7 | 43.476 / 48.558 | 19.398 / 19.809 | 7 → 0 |
| Field motion | 2,140 | 2.851 / 17.079 | 1.037 / 13.513 | 0 → 0 |
| Walking prompt | 105 | 6.197 / 17.079 | 2.731 / 13.513 | 0 → 0 |
| Dodge motion | 937 | 3.370 / 4.309 | 0.906 / 7.488 | 0 → 0 |
| Strike bar | 260 | 2.445 / 2.478 | 0.804 / 7.696 | 0 → 0 |
| Leaving pause | 1 | 48.645 | **20.380** | 1 → 0 |
| Title full | 2 | 81.959 / 83.823 | 40.781 / 40.899 | 2 → 2 |
| Ending full | 1 | 51.299 | 43.994 | 1 → 1 |

### The four original endings and the forced-field survey

(Phase 3 measurement of the original four routes; Phase 8 added the
fifth ending, REMEMBRANCE, which reuses this Tide Bell composition —
its host renderer checks are in [ECHOES.md](ECHOES.md), and no timing
claim is made for it here.)

| Route | 3.1 full redraws | 3.2 full redraws | Missed frames |
| --- | ---: | ---: | ---: |
| CHORUS | 47.368 / 86.579 | 19.902 / 44.338 | 97 → 4 |
| SILENCE | 48.491 / 86.579 | 20.714 / 44.338 | 90 → 4 |
| ECHO | 48.243 / 86.579 | 20.476 / 44.338 | 92 → 4 |
| NIGHT WATCH | 47.948 / 86.579 | 20.483 / 44.703 | 94 → 4 |
| Survey (forced PAUSED→FIELD, 42 rooms) | 67.151 / 77.958 | **28.770 / 31.540** | 42 → **0** |

Each route's four remaining misses are two title paints, the intro and the ending — full-screen typography that repaints deliberately (40.5–44.7 ms). Every room, door, dialogue, menu, battle and pause transition in all four routes now fits inside one frame.

### Build flags (release transfer file / raw image)

| Variant | Transfer file | Raw | Verdict |
| --- | ---: | ---: | --- |
| Stock (`-Oz`, chosen) | **23,110 B** | 41,653 B | shipped |
| `SF_FPS=25` | 23,099 B | 41,672 B | verified: TEST runs at 40.000 ms, 0/256 wrap failures |
| `SF_FPS=20` | 23,098 B | 41,672 B | verified: TEST runs at 50.000 ms, 0/256 wrap failures |
| Link-time optimisation | 23,156 B | 41,842 B | rejected: larger and no `.su` stack data |
| `-Os` | 23,373 B | 42,890 B | rejected: slower on survey/demo/retry |
| `-O2` | 24,758 B | 50,783 B | rejected: 1,648 bytes larger for no speed gain |
| `-ffunction-sections` + `--gc-sections` | — | — | not used: the only check compared against a stale reference and no in-tree device run proves the win |

### Size, stack and data

Release text 27,265 B, rodata 13,709 B (3.1: 25,898 / 12,578); debug text 27,840 B, rodata 14,325 B. Writable static data is unchanged at **360 bytes** (D052C6–D0542E), `Game` is still 323 bytes, and there is no heap, floating point or `printf`. Peak measured stack: release 191 B (`save_write` 52, `draw_field` 45, `nearby` 30), debug 176 B, v13 release 176 B.

## Guarantees

- **16,667 frames vs 3.1:** live state and pixels exact; only the version text differs (196 pixels, title and credits).
- **Autotester:** 19 CRC captures, 27 checks, relaunch, the legacy (8,80) save byte-identical to 3.1, MODE ghost, stall detection, counter wrap (0/256 failures) and 36/36 injected state faults — across release, debug and v13 release.
- **Gameplay:** identical controls, pause semantics, dialogue, encounters, saves and 20–30 Hz pacing. Engine test at 30 Hz: render 1.376/3.286 ms, step 33.333/33.365 ms.
- **Host:** `make test` 23 groups green under ASan/UBSan (the original 21 plus the Phase 4 `movement()` and `faces()` groups); `python3 tools/verify.py` checks both images against the sources and the v13 ZX0 stub.

## Limits

- Simulated core only — no physical CE, no ROM dump, no hardware timing guarantee. The cold title, intro and ending still exceed one frame (40.5–46.2 ms) by design.
- The release grew 1,798 bytes over 3.1 (21,312 → 23,110); the debug image grew 2,776 bytes. LTO, `-Os`, `-O2` and GC-sections were measured and rejected or left unproven as above.
- The GitHub repository description edit was rejected with HTTP 403 (`Resource not accessible by integration`): the integration lacks **Administration: write**. The required text is the README's first paragraph; see [AUDIT.md](AUDIT.md).

## Phase 4: directional player rendering

The field renderer gained a frame index, not a new engine:

- **Seven new plain sprites** (`HERO_W`, `WALK_W`, `HERO_N`, `WALK_N`, `HERO_E`, `WALK_E`, `WALK_S`) were appended to the existing `art.c` table after `DRAGON`, outside the `LIGHT..LAMP` RLET branch, with FNV-1a hashes pinned in `tests/test_render.c` (25 sprites total). The original `HERO` south frame is byte-identical to 3.2.
- `draw_field()` selects `hero[facing][(walk >> 2) & 1]` — four directions × two frames at **7.5 Hz** (one frame per four movement steps) — through an eight-byte `static const` table. The parity bob was removed.
- **Pixel evidence:** across nine route replays the only non-version pixel differences lie inside the player's 22×24 patch box (7,818–218,045 pixels per route, zero on bruise/retry where the player never moves); the version text differs by 217 pixels (title) / 460 pixels (suite). Every other pixel matches 3.2 exactly.
- **Cost:** warm field render mean 0.293 → 0.318 ms (simulated CEmu); step timing unchanged at 33.333 ms mean; cold full rooms unchanged within noise (19.1–19.8 ms).
- **Tests:** `faces()` draws all 4 × 8 frames with the real field renderer and compares opaque pixels against the authored art; `movement()` proves the pacing rules. Host totals: 23 groups, 2,225 cold paints.

## Screenshots

All images are 320×240 in the game's original palette.

| Image | Shows |
| --- | --- |
| [title](images/title.png) | Boot title with the `SoulFallCE 4.2` tag |
| [options](images/options.png) | Settings page (4.2 capture, unchanged layout) |
| [credits](images/credits.png) | Credits page (4.2 capture, `4.2` tag row) |
| [field](images/field.png) | Wreck Beach with the new south-idle hero sprite |
| [pip](images/pip.png) | Dialogue full redraw over an intact room |
| [bellwood](images/bellwood.png) | Room redraw (4.2 capture: new hero frames) |
| [lamplow](images/lamplow.png) | Room redraw (4.2 capture: new hero frames) |
| [clack](images/clack.png) | Strike bar, 0.804 ms mean redraw |
| [dodge](images/dodge.png) | Boss dodge field |
| [engine-test](images/engine-test.png) | Engine test, running |
| [engine-paused](images/engine-paused.png) | Engine test, paused |
