# Phase 15 — Full Gameplay Audit, Bug Fixes and Softlock Prevention

**Version 14.3.** This report records a gameplay-wide audit of the
existing eight-room, six-Keeper, seven-ending game, the defects it
confirmed, the fixes and regression tests that were applied, and the
routes and systems that passed. It is a reliability phase: no new
rooms, keepers, endings, mechanics, items or storylines were added,
no functioning system was redesigned, and no difficulty, battle,
movement or puzzle rule changed.

## 1. Scope and methodology

Every system below was audited against the actual source and the
executable test harness — never against documentation alone:

| Area | What was inspected |
|---|---|
| Startup, title, scene transitions | Boot hold, every title row, New Game, Continue, Options, Credits, Engine Test, Endings, pause/resume from field, dialogue and every battle scene, DEL/CLEAR/MODE/ENTER/2nd/arrows, invalid scene/resume/row fail-closed paths |
| Movement, eight rooms | `rooms[]` reciprocity, `can_stand` footprint arithmetic, doorway bands on both axes, diagonal stride, wall slide, facing, spawn points on every crossing, reachability of every objective/keeper/cache/fragment/sign/exit/Tide Bell |
| Exploration, progression | Letter (unsent/carried/delivered), four caches, three Echoes, three chimes and every tune state, spring, stock limits (bun ≤ 4, tea ≤ 3), charm unlocks and the cycle, Glass Shoal station order and recovery, Glass Song once-only reward, Morrow's optional status, all progress bits and their save gates |
| Six Keeper encounters | Entry, ACT rows and trust, wrong answers, FIGHT marker/damage, items, Mercy/Spare/Retreat, defeat/death/retry, attack selection, soul movement, collision, guard windows, difficulty/charm modifiers, re-entry after every outcome |
| Difficulty × charms | 3 modes × 4 charms × all encounters, power arithmetic (no wrap, no negative), guard windows 30/45/20, unlock failures, mid-run switching |
| Seven endings | Full Tide Bell priority (Stay → WATCH unconditionally, TIDELIGHT → DAYBREAK → older five), prerequisite matrix over Morrow unresolved/defeated/spared × Glass Song absent/complete × missing Echoes/caches/letter/chimes, all seven reached by real routes |
| Saves, ending archive | Both checkpoint slots and alternating writes, CRC/malformed/out-of-range records, every compatibility fixture, failed I/O paths, one-good-copy recovery, ambiguous ordering, archive fail-closed rules, bit 6 / reserved bit 7, archive↔checkpoint separation |
| Map, Journal, gallery | Eight nodes, reciprocal links, lock colours, keeper lights, Journal accuracy and read-only guarantees, seven gallery rows, wrap, locked rows, damaged-archive notices, live vs archived views |
| Rendering and bounds | Every reachable screen, text clipping, sprite/room/tile/keeper/ending index validity, incremental vs cold equality, page swaps, bounds asserts in the fake renderer |

Method: line-by-line review of all 4,478 lines of `src/`, targeted
adversarial probes compiled against the real harness with ASan/UBSan,
static analysis (`gcc -fanalyzer` at `-O1` and `-O2`), and the full
host suite. Every candidate defect was reproduced before it was
classified; nothing was changed without a demonstrated reason.

## 2. Defects found and fixed

Two defects were confirmed. Both were reproduced with the real
sources before the fix; both regression tests fail on the pre-fix
code and pass after it.

### SF-15-001 — Bell Crown's locked east door names the wrong keeper

- **Severity:** Medium (navigation/interaction: misleading guidance;
  the gate itself works and no progression is blocked).
- **File/function:** `src/dialogue.c` → `interact()` default branch
  (locked-door message).
- **Preconditions:** Bell Crown, Vesper unresolved, standing in the
  east doorway band (x ≥ 241, y 69..91) — the Glass Shoal landing is
  locked.
- **Reproduction:** press 2nd at the doorway.
- **Expected:** a message about Vesper/the east landing, matching the
  footer's `Locked gate` and the room's actual gate rule.
- **Actual:** `Gale bars the stair.` — the message for Wind Stair's
  north gate; Gale has nothing to do with Bell Crown.
- **Root cause:** the default branch only special-cased QUAY and
  LOCKS and treated everything else as Gale's stair; the fourth
  gated doorway (CROWN east, added with Glass Shoal in 12.2) fell
  through to the wrong message.
- **Fix:** a CROWN branch before the Gale fallback:
  `Vesper bars the east landing.` (measured 199 px, inside the
  dialogue line budget of ~253 px). The three older gates keep their
  exact strings.
- **Regression test:** `locked_door_messages` (new group) drives the
  real `world_step(0, OK)` at all four gated doorways and pins each
  exact message plus the `Locked gate` footer target, and checks the
  post-Vesper destination name.
- **Verification:** fails before the fix
  (`Assertion 'game.talk.page && !strcmp(...)' failed` on the Crown
  entry), passes after.

### SF-15-002 — prompt and interaction helpers do not validate direct inputs

- **Severity:** Low (robustness: undefined behaviour only on inputs
  the game's own producers never yield; no in-game sequence reaches
  them — proven by the single-producer audit below).
- **File/function:** `src/world.c` → `target_name()`; `src/dialogue.c`
  → `interact()` (BOARD, KEEPER, CACHE/chest, BELL branches).
- **Preconditions (reproduced):**
  1. `target_name(EXIT_W)` with `room == BEACH` (west is `SEALED`)
     → reads `rooms[255]` — UBSan: `index 255 out of bounds for type
     'Room [8]'` at `world.c:359`.
  2. `target_name(KEEPER)` in a keeper-less room → `keeper_names[6]`
     out of bounds.
  3. `interact(BOARD)` in Bell Crown → dereferences the designated
     NULL hole `boards[CROWN]` (Crown has no sign) → crash.
  4. `interact(KEEPER)` in a keeper-less room → `enemies[6]` out of
     bounds.
  5. `interact(CACHE)` outside the four cache rooms → would set a
     non-cache progress bit (`BIT(QUAY)` collides with
     `MEMORY_KEEL`, `BIT(CROWN)` with `MEMORY_DAWN`).
  6. `interact(BELL)` outside Bell Crown → would open the final
     choice and record an ending from the wrong room.
- **Expected:** every helper fails safe with a valid message and no
  state change, no OOB read and no crash.
- **Root cause:** the helpers trusted their caller. The game's only
  producer of these tiles is `nearby()` over the static room maps,
  which never yields a sealed exit, a signless room's board, a
  keeper-less room's keeper, a chest outside the four cache rooms or
  a foreign bell — so no gameplay sequence reaches these paths — but
  the functions themselves were not safe against direct input.
- **Fix:** bounds-first guards, matching the codebase's existing
  fail-safe convention (`memory()`, `keeper_sprite()`,
  `charm_unlocked()`, the journal helpers):
  - `target_name`: unknown room → `Inspect`; exit dir > SOUTH or a
    sealed/unknown destination → `Sealed door`; keeper-less room →
    `Inspect`. Existing reachable answers (`Locked gate`, room names,
    `Tide Bell`, station names) are unchanged.
  - `interact(BOARD)`: NULL sign → `Nothing to read here.`
  - `interact(KEEPER)`: keeper id ≥ KEEPERS → `No one is here.`
  - `chest()`: room not in `CACHE_ROOMS` (or room ≥ ROOM_COUNT,
    before `BIT()` can shift out of range) → `There is no chest
    here.` and no progress bit is written.
  - `interact(BELL)`: room ≠ CROWN → `There is no bell here.` and no
    ending is chosen.
- **Regression test:** `invalid_input_safety` (new group) exercises
  all six inputs and asserts the safe strings, `scene != ENDING`, and
  that `progress` stays 0 after a foreign chest.
- **Verification:** fails before the fix (UBSan `index 255 out of
  bounds` at `world.c:359`), passes after.

## 3. Audited — confirmed working, no change made

The following were examined and found correct or intentional; they
are recorded so the audit is complete and no issue is silently
dropped:

- **Checkpoint ambiguous ordering** (`save.c` `latest`): a crafted
  equal-serial or 128-apart pair is resolved deterministically (slot
  B for equal serials) and a load never writes; the next save always
  rewrites the non-selected copy, so the selected record survives.
  Normal play keeps the two serials adjacent (writes always target
  the older/missing copy), so the ambiguous case cannot arise without
  handcrafted corruption. The archive, whose unlocks are one-way,
  deliberately fails closed instead (union + refuse write) — that
  asymmetry is by design.
- **Engine Test CLEAR exits the program** (paused or not) — the
  panel footer says `CLEAR: exit` in both states; consistent.
- **Plain dialogue ignores DEL** — its footer offers only
  `2nd / ENTER: next  CLEAR: pause`; DEL cancels choice dialogs only,
  exactly as advertised.
- **No key repeat in menus** — actions are press-edge triggered;
  movement reads held keys; simultaneous presses resolve by fixed
  precedence (CLEAR > OK in the field, OK > arrows, forward tide key
  over back) and were exercised by the input-transition suite.
- **Forced Shell equip on letter delivery** — narrative intent
  (`Here. I've tied it on.`); Shell stays unlocked and switchable.
- **VESPER refuses Retreat** (`Back` returns to the command menu) —
  the final encounter's rule, labelled honestly in the UI.
- **Pause cursor after a cancelled LEAVE returns to Resume** — safe,
  tested fail-closed cursor behaviour.
- **All in-game array indexing** (sprites, rooms, keepers, endings,
  chimes, notes, hints, replies, atlas, journal, gallery) is bounded
  by validated scenes, static asserts or explicit guards; the render
  fake's bounds asserts cover every drawn pixel.

## 4. Softlock and progression review

- **Reachability:** Beach → Locks (Clack) → Lamplow → Bellwood
  (chimes → Briar) and Ink Grotto (Nib) → Wind Stair (Gale, needs
  both branches) → Bell Crown (Vesper) → Glass Shoal (Morrow) is
  open in that order; every gated passage was checked from both
  sides, and every crossing spawns on standable ground (pinned by
  the doorway geometry group).
- **No permanent traps:** locked doorways block movement but leave
  the player free to retreat; death restores HP and entry stock;
  retreat re-opens the encounter; a wrong chime resets to a recoverable
  state; a wrong Glass Song station scatters to step 0 with no Player
  byte changed; the sequence resets on every room crossing and at the
  title, and never blocks the endings.
- **No lost collectibles:** the letter can always be re-asked, caches
  and Echoes are once-only and never missable, the spring is
  repeatable, charms unlock from permanent flags, and stock limits
  cannot be exceeded by any legitimate order of actions.
- **Endings:** all seven are reachable through real play (proven by
  full-route groups that drive field input, not by assigning fields);
  the optional pair (Morrow, Glass Song) can only lift DAYBREAK to
  TIDELIGHT, never block an older ending.

## 5. Tests

All 68 Phase 14 groups and every assertion in them were preserved.
Two focused groups were added (both proven to fail on pre-fix code):

| New group | File | Covers |
|---|---|---|
| `locked_door_messages` | `tests/test_game.c` | SF-15-001: all four gated doorways via real `world_step` input, exact messages, `Locked gate` footer, post-Vesper destination name |
| `invalid_input_safety` | `tests/test_game.c` | SF-15-002: sealed/garbage exits, unknown room, keeper-less keeper, signless board, foreign chest (no progress write), foreign bell (no ending) |

**Result: 70 groups (51 logic/check + 19 render), 2,778 cold paints**
— the two new groups are logic-only, so the cold-paint total is
unchanged from 14.2. ASan and UBSan stay enabled exactly as before
(`-fsanitize=address,undefined -fno-sanitize-recover=all` in
`tests/check.mk`), and `gcc -fanalyzer` reports nothing at `-O1` and
`-O2`. The full render suite (incremental vs cold byte equality,
bounds asserts) re-ran green after the fixes.

## 6. Environment and hardware-testing limitations

- All results above are **host** results: Linux gcc with the project's
  fake FileIOC/GraphX/KeypadC, under ASan/UBSan.
- The native programs were compiled with the pinned CEdev v13.0
  toolchain (`ez80-clang` SHA-256 `48be1659…`, repo `2ff86f98`) and
  passed `tools/verify.py` for both release and debug. Compilation is
  not execution.
- **No CEmu run and no physical calculator test was performed.** Native
  CEmu core runs with simulated OS calls last reproduced at 4.2; later
  phases (including 14.3) could not repeat them because no TI-OS ROM
  is available from permitted sources and the CEmu GUI needs Qt
  packages this environment cannot install. No ROM was downloaded.
  Keypad hardware, VAT, USB transfer and on-device timing are
  therefore **untested in this environment**; the 30 Hz pacing claim
  remains a host measurement.

## 7. Deferred issues

None. No Critical or High defect was found; both confirmed defects
were fixed and regression-tested in this phase. The design notes in
section 3 are intentional behaviour, not defects.

## 8. Budgets and release (14.3)

| Measure | 14.2 | 14.3 | Budget |
|---|---:|---:|---:|
| Native release program | 29,529 B | **29,662 B** | ≤ 30,500 B |
| Debug program | 57,699 B | **57,959 B** | — |
| Writable `.bss` | 381 B | **381 B** | ≤ 400 B |
| Largest stack frame | 52 B | **52 B** | ≤ 52 B |
| Test groups | 68 | **70** | ≥ 68 |
| Cold paints | 2,778 | **2,778** | — |

The fixes cost **133 release bytes** (29,529 → 29,662), 838 bytes
inside the 30,500-byte target, with static RAM and the largest stack
frame unchanged. SHA-256: release
`32cda694b8fe784ec9c9b8cbc4ffa597c61f1b72787fc7a91c86638bc6be05b4`,
debug `dbc6ebd54fb139a25c8a1bbdc49d548d8edae47ea702fe902506a9db5303098f`.
The save contract is untouched: `Player` 12 bytes, record 18 bytes,
`SAVE_VERSION` 1, `SFCEVA/B` and `SFCETA/B`, archive mask `0x7f`,
ending ids 0–6, no new progress bit.
