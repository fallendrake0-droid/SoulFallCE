# DAYBREAK — the secret sixth ending

**Version 11.2** adds **DAYBREAK**, a genuine sixth ending (id 5), not a
label on an old one. It appears in the final Tide Bell decision, in the
ending archive as its own bit, in the Endings gallery as its own row and
in the ending view as its own title, text and artwork. The original four
endings and REMEMBRANCE keep their exact meanings, ids and art.

## The six endings

| Id | Name | Archive bit |
|----|------|-------------|
| 0 | `CHORUS` | bit 0 |
| 1 | `ECHO` | bit 1 |
| 2 | `SILENCE` | bit 2 |
| 3 | `NIGHT WATCH` (`WATCH`) | bit 3 |
| 4 | `REMEMBRANCE` | bit 4 |
| 5 | `DAYBREAK` | bit 5 |

`enum Ending { CHORUS, ECHO, SILENCE, WATCH, REMEMBRANCE, DAYBREAK,
ENDING_COUNT }` keeps ids 0–5 and makes `ENDING_COUNT` (6) the one
authoritative bound: the gallery, the renderer, the save validator and
the archive all compare against it, never against `REMEMBRANCE`.

## Unlock requirements — all five, at the final choice

DAYBREAK fires only when **every one** of these holds at the moment the
final Tide Bell decision is answered with *Ring bell*:

1. `(game.p.spared & STORY_KEEPERS) == STORY_KEEPERS` — all five story keepers spared (the optional Morrow bit is never read);
2. `(game.p.progress & MEMORY_FLAGS) == MEMORY_FLAGS` — all three
   memory Echoes collected (Keel, Lantern, Dawn);
3. `(game.p.progress & CACHE_ROOMS) == CACHE_ROOMS` — all four
   caches opened;
4. `game.p.letter == DELIVERED` — Pip's letter delivered to Fen;
5. `game.p.tune == 3` — all three chimes played.

The check is one small pure helper, `daybreak_ready(const Player *)`
in `world.c`: it reads the Player, never writes, and a `NULL` player
returns false. It reads nothing else — not difficulty, not the equipped
charm, not HP, not inventory counts, not text speed, not completion
order. All four charm states and all three Tide difficulties are
compatible; `difficulty_routes` proves the full route ends in DAYBREAK
under Standard, Gentle and Tempest, and `daybreak_rules` rings it with
every charm equipped.

**Not required:** Tideglass (or any charm) equipped, any HP threshold,
any inventory amount, any difficulty, any particular collection order.

**Not required (Phase 12):** **Morrow** — the optional sixth keeper in
Glass Shoal — is not one of the five conditions and is never read by
`daybreak_ready()`. The helper still tests `spared & STORY_KEEPERS`
(bits 0..4 only): sparing or defeating Morrow changes nothing here,
and `daybreak_rules` / `story_ending_compat` prove DAYBREAK fires with
Morrow unmet and that a Morrow-only state rings no Daybreak.

## Final-choice priority (exact)

| Order | Condition | Ending |
|-------|-----------|--------|
| 1 | *Stay* chosen (the right-hand option) | `WATCH` — always, unconditionally |
| 2 | all five preconditions above | `DAYBREAK` |
| 3 | all three Echoes **and** all five story keepers spared | `REMEMBRANCE` |
| 4 | all five story keepers spared | `CHORUS` |
| 5 | no keeper spared | `SILENCE` |
| 6 | otherwise | `ECHO` |

- **Why Stay → WATCH:** staying is a different answer to the same
  question; the watch is what you chose to do instead of ringing, so it
  outranks every ringing outcome. This is unchanged from 8.2.
- **Why REMEMBRANCE stays reachable:** miss **any single one** of the
  five preconditions (one cache, the letter, one chime, one Echo, one
  unspared keeper) while holding all three Echoes and sparing everyone,
  and the decision falls through DAYBREAK to REMEMBRANCE. `daybreak_rules`
  asserts each of those fall-throughs explicitly; the older
  `final_choice` matrix still rings REMEMBRANCE from Echoes + spares
  alone because a fresh game meets none of the other four conditions.
- The original four endings are decided exactly as before when DAYBREAK
  does not apply.

## Archive format — six bits, same seven bytes

- The record stays **seven bytes**, format version 1, AppVars
  `SFCETA`/`SFCETB`, sequence numbers, CRC-16/CCITT, fail-closed
  writes, read-back verification and the same recovery rules.
- `ARCHIVE_VALID_MASK` grows **`0x1f` → `0x3f`**: bits 0–5 are valid
  (bit 5 = DAYBREAK), bits 6–7 are rejected on read.
- `archive_record()` accepts ids 0–5 and rejects any id at or above
  `ENDING_COUNT` **without writing**; a failed DAYBREAK write sets no
  bit, and the ending screen's `DEL` retry works as before.
- **Compatibility:** records written by 1.0–7.2 (mask `0x0f`) and by
  8.2–10.2 (mask `0x1f`) load unchanged — old binaries simply never
  wrote bit 5. One-way: a **10.2 or earlier binary rejects a record
  with bit 5 set** (its mask stops at `0x1f`); nothing here claims
  otherwise. Downgrading means playing on the older binary without the
  Daybreak record — there is no migration back.
- The archive is independent of the checkpoint: no `Player` byte, no
  save field, no AppVar name and no save version changed. 11.2 loads
  every 10.2 checkpoint, and every checkpoint 10.2 could load.

## Gallery and title (layout and controls)

- The title keeps its six rows; the **Endings** row label reads
  **`Endings n/6`**, counted from the valid bits of the verified mask,
  or **`Endings n/a`** when the archive cannot be trusted.
- The gallery now has **six rows** — `CHORUS`, `ECHO`, `SILENCE`,
  `NIGHT WATCH`, `REMEMBRANCE`, `DAYBREAK` — at `y = 62 + 19*i`
  (row 6 at y157, its label at y163). The locked-row notice band moved
  from y160 to **y178 (text y179)** so the sixth row fits inside the
  320×240 panel with the frame at y196.
- Controls are unchanged: arrows move (wrap at both ends, 5 ↔ 0),
  `2nd`/`ENTER` opens an unlocked row (read-only archived view) or
  shows `Not yet discovered` on a locked row, `DEL`/`CLEAR` returns to
  the title with **Endings** selected, and returning from an archived
  ending lands on the same row. The gallery never reads or writes the
  Player or the checkpoint.
- The Daybreak ending view uses its own original composition (the shore
  at sunrise: the house, a plus-shaped sun, the first light on the
  water, the last two stars) built from existing GraphX primitives and
  sprites; the live and archived views are pixel-identical, only the
  caption line differs (`Voices: n / 5` live, `From the archive` when
  opened from the gallery).

The Phase 13 Glass Song (progress bit 7, `SHOAL_RESONANCE`) is
deliberately **not** a sixth condition: `daybreak_ready()` reads the
same five Phase 11 facts as before and ignores resonance entirely, so
singing or not singing the song can neither unlock nor block DAYBREAK.

## Tests (61 groups, 2,724 cold paints)

All 45 Phase 10 groups were preserved; four groups were added below
(Phase 12 later grew the suite to 55 groups and 2,651 cold paints —
see [SHOAL.md](SHOAL.md); Phase 13 grew it to 61 groups and 2,724
cold paints, with `resonance_rules` replaying every ending through the
real final choice with progress bit 7 set and confirming
`daybreak_ready` still ignores it — see [RESONANCE.md](RESONANCE.md)):

- **`daybreak_rules`** — the full decision matrix through the real
  TALK interaction (all five → DAYBREAK, Stay → WATCH, each single
  precondition missing → REMEMBRANCE, missing Echo → no DAYBREAK,
  unspared keepers → ECHO/SILENCE/CHORUS as before), every charm and
  every difficulty giving the same result, order independence, NULL and
  out-of-range inputs false, and proof the helper mutates nothing.
- **`daybreak_route`** — two full peaceful playthroughs with real,
  deterministic inputs: the scripted route and a variant collecting the
  three Echoes last in reverse order (Dawn, Lantern, Keel); letter,
  chimes, four caches and five spares verified; the final choice
  changes no Player byte; the ending lands in the archive as bit 5; the
  mid-route checkpoint still loads.
- **`daybreak_archive`** — all six ids record to mask `0x3f`, old
  `0x1f`/`0x0f` records load unchanged, bits 6–7 invalid, ids ≥ 6
  rejected without writing, idempotence, a failed DAYBREAK write sets
  no bit and retries, sequence wrap, backup recovery and ambiguous
  ordering still fail closed with bit 5 in the union, and a checkpoint
  round-trip never touches the mask.
- **`daybreak_view`** — the renderer: `Endings n/6` and `n/a`, six
  labels, row 6 selectable with wrap at both ends, the highlight bar
  and label, locked styling (dim, unopenable), the same neutral art
  live and archived with only the caption differing, the notice band at
  its new y, and every incremental step (moving onto/off row 6, opening
  locked and archived rows, returning from DAYBREAK, showing and
  clearing an archive error) byte-identical to a cold repaint.

## Limitations

- The host suite runs the real game logic and renderer against
  deterministic fakes; it does not execute the CE rasterizer, the
  physical keypad, TI-OS or USB.
- Native CEmu core runs with simulated OS calls were last reproduced
  for 4.2; later phases (including this one) are blocked from
  repeating them because no TI-OS ROM is available from permitted
  sources and the CEmu GUI needs Qt packages this environment cannot
  install. **DAYBREAK has not been run on a physical calculator or
  under CEmu in this environment** — its behaviour is proven by the
  host suites only.
- The 30 Hz pacing claim is a host measurement, not a hardware
  performance guarantee.
