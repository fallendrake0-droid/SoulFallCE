# Phase 17 — World and Story Enhancement

**Version 16.3.** This report records the Phase 17 world/story audit,
the improvements shipped, the rules that keep the narrative coherent,
and the tests and measurements behind them. No room, keeper, ending,
item, charm, difficulty, save field or story gate was added or
changed; every improvement lives inside the existing world.

## 1. Audit — the actual player-facing problems

The audit read every room description, sign, objective, keeper
dialogue branch, Pip/Fen exchange, lamp response and visual state in
`src/world.c`, `src/dialogue.c`, `src/enemies.c`, `src/field.c`,
`src/game.c` and `src/ui.c`, and reproduced each finding through the
executable host harness.

### Room-by-room findings

| Room | Purpose today | Weakness found (evidence) | Action |
|---|---|---|---|
| Wreck Beach | Opening, Pip's letter, Keel memory, first cache | Pip's reply after delivery never mentions the Keel that lies under his own beach (`mail()` DELIVERED is one fixed page); the beach itself only changes when the memory dims | Contextual Pip page (§3); Pip glow after delivery (§5) |
| Salt Locks | Clack, tutorial sign, cache | The tutorial board keeps saying "Try ACT and read the keeper" after Clack is already resolved and the east gate stands open (`boards[LOCKS]` is static) | Post-resolution board variant (§4) |
| Lamplow | Fen, letter hand-in, spring, Lantern memory, north/south gates | The field objective never mentions the carried letter even though Fen is standing there (`objective()` QUAY branch reads only keeper bits, while the pause hint *does* say "Letter for Fen"); the harbour never reflects the delivered letter; Fen's delivery follow-up ignores the Lantern memory of his own harbour | Objective branch (§2), harbour/Fen glow + contextual Fen page (§3, §5) |
| Bellwood | Chime sequence (Rain→Bud→Flower), Briar | The sign presents the chime order as forever unfinished, even after all three notes hum (`boards[WOOD]` static, while `chime()` already knows `tune == 3`); the wood itself shows no reaction to the completed sequence (chime tiles light, nothing else) | Three-state board (§4); great-tree glow (§5) |
| Ink Grotto | Nib, Lens cache, Dawn memory | The sign keeps advertising the Lens after the chest is looted and empty (`progress` bit set, board unchanged); Nib's follow-up never acknowledges the dawn he paints when the player actually carries it out of his own pools | Post-loot board (§4); Nib contextual page (§3) |
| Wind Stair | Gale, war-orders sign, cache | The carved quote says "Gale still waits on this stair" forever — after resolution she does not wait; no physical trace of the white feather from her defeat line ever appears | Post-resolution board (§4); feather glow (§5) |
| Bell Crown | Vesper, Tide Bell, final choice (deliberately no sign) | No sign added (established feature). The bell itself never acknowledges that Vesper's resolution is what makes it touchable | Bell glow after Vesper (§5) |
| Glass Shoal | Optional Morrow, three pools, Glass Song | The sign's clue correctly stays available before prerequisites; after the song is sung it still gives instructions that no longer apply | Post-song board acknowledgement (§4); pools already react (Phase 13, unchanged) |

### Character findings

- **Defeated keepers share one line.** `keeper()` in `dialogue.c`
  answers every defeated keeper with the single lamp line "A cold
  stone. / It used to know a song." — the stone in Ink Grotto says
  exactly what the stone on Wind Stair says.
- **Spared keepers never follow up.** Each `after` line in
  `enemies.c` is a single fixed page with no awareness of anything
  the player has done since (letter, Echoes, caches, song).
- **Pip and Fen stop at the letter.** Their DELIVERED pages are
  fixed; neither ever reacts to the Keel memory on Pip's own beach,
  the Lantern memory in Fen's own harbour, or any keeper milestone.
- **Lamp restraint.** The lamp already answers chests, memories,
  chimes, stations and doors well; it has no acknowledgement for the
  fourth cache or the third Echo — the two discoveries the journal
  totals advertise.

### What is already working and must remain unchanged

- The letter's three states, its choice pages, the Shell reward and
  every reply — all save semantics preserved.
- Every ACT hint, reply, wrong-answer, peace, defeat and `after`
  base line; all six voices; the defeat/spare distinction.
- The chime puzzle, all four caches, all three Echo memories, the
  Glass Song clue and prerequisites, the Bell Crown signlessness.
- `objective()` as the single authoritative source for field, pause,
  map and journal; every currently pinned objective string.
- All seven endings, their prerequisites and priority order; Morrow
  optional; the five original keeper requirements.
- Visual state derived only from `Player` bytes — the memory glow,
  the opened chest lid, the progressive chime letters, the keeper
  portrait states, the Glass Song station lights.

### Constraints discovered from the test harness (binding on design)

- `introduction()` must stay exactly two pages, Pip's UNSENT offer
  exactly one page with the choice on it, its reply exactly one page,
  and the Tide Bell's pre-choice script exactly one page — the
  scripted routes tap through them with fixed counts.
- No-choice dialogues (boards, chests, memories, chimes, keeper
  follow-ups, Fen) are fully drained by `visit()`, so extra pages are
  safe there.
- `peace` and `defeat` responses must stay single-page (route tap
  counts resolve them in place).
- The field footer fits an objective of at most 18 characters.

## 2. Objective-state behaviour

`objective()` gains one branch: standing in Lamplow with Pip's
letter carried now points at Fen ("Deliver the letter") before the
keeper gates. Every other room's objective was audited against the
full state matrix (cleared/spared keepers, both Lamplow letter
branches, chime progress, caches, Echoes, Vesper's gate, Morrow's
optional resolution, Glass Song completion) and already reflects the
room's true state without ever sending the player to a completed
mandatory task or implying that Morrow or the Glass Song is required
for an older ending. The same function remains authoritative for the
field footer, the pause hint, the world map and the Field Journal;
it returns stable string-literal pointers, so pointer identity across
reads is preserved.

## 3. Character reactions (rule set)

Reactions are read from the existing `Player` bytes only — no new
state, no copy of progress, and re-reading a reaction never grants
anything.

- **Pip** keeps his three letter pages byte-for-byte; after delivery
  he says nothing more (restraint: the reply itself is the beat).
- **Fen** keeps the delivery exchange byte-for-byte. A later visit
  gains one page when the Lantern memory is found — his harbour's
  lamp burns again.
- **Six spared keepers** keep their exact `after` line as page one;
  a second page appears only under the milestone that belongs to
  that character: Clack counts all four caches, Briar hears all three
  Echoes, Nib's carried Dawn, Gale's delivered mail boat, Vesper's
  Keel light, Morrow's completed Glass Song. Each follow-up is a
  single line — the lamp does not lecture.
- **Six defeated keepers** get their own stone line each — short,
  elegiac, unmistakably not a reconciliation, and never equal to any
  spared line.
- **The lamp** explains nothing extra: the fourth cache and the third
  Echo are acknowledged by the journal counts and the open-chest /
  collected-echo pages that already existed.

## 4. Context-aware signs

`board_text()` is a data-driven selector over one row per state
(tested in order, falling back to the established fresh `boards[]`
literals), keyed only by `Player` bytes:

- **Salt Locks** — after Clack: one line, the gate is open; the
  tutorial and its dodge page stay verbatim before the fight.
- **Lamplow** — three states: the original two-note directions;
  one keeper down ("One note still rings."); both down ("North gate
  is open."). The remaining direction lives in the fresh page, the
  map and the journal.
- **Bellwood** — two states: the original order puzzle; all three
  notes sung ("All three notes sung."). The chime notes and the
  keeper page carry the finer detail.
- **Ink Grotto** — after the chest is looted, the sign reports the
  open chest; before, the original clue.
- **Wind Stair** — after Gale, the watch ends; before, the sailor's
  words unchanged.
- **Bell Crown** — no sign, ever ("Nothing to read here.").
- **Glass Shoal** — the clue pages are byte-identical before and
  after the song (always discoverable, no acknowledgement variant).
- **Wreck Beach** — the controls sign is evergreen, unchanged.

Signs remain read-only: opening one twice changes no byte.

## 5. Environmental visual reactions

All glints are drawn with the existing `star()` primitive from
`Player` state inside the existing room draw — no new sprite ids, no
animation timer, no second progress copy, nothing outside 320×240,
nothing over the footer, HUD or prompt. PIP, FEN and BELL already
carry feature()'s generic shine star at y-6, so their reaction sits
at y-14 (one star above), where it never duplicates the permanent
one; the other sites are star-only:

| Room | Trigger | Glint |
|---|---|---|
| Wreck Beach | letter delivered | sun star at Pip's (168,106) |
| Lamplow | letter delivered | sun stars at Fen's (120,74) and both pier lamps (136,34) and (184,34) |
| Bellwood | all three chimes sung | sun star on the great tree (88,34) |
| Ink Grotto | chest looted (Lens taken) | sun star on the ink pool (152,80) |
| Wind Stair | Gale resolved | ivory feather-star on the stair column (136,50) |
| Bell Crown | Vesper resolved | sun star above the Tide Bell's shine (152,42) |
| Glass Shoal | — | unchanged: the station lights already react |

The table lives in `glint()` (src/field.c): one row per site with
its condition, room and offset. `stable_field()` learns that talking
to Fen can light the harbour, so closing his dialogue repaints the
room exactly like a chest or a chime; the delivery itself repaints
on close through the same path.

## 6. Dialogue limits and rendering safeguards

Every authored page keeps the existing contract: at most three lines
per page (the renderer stops at the third), new lines at most 30
characters (verified with `gfx_GetStringWidth` against the x59..308
text column), form feed between pages, `begin_text`'s 255-byte page
limit respected, and no runtime wrapping. A single transient `more`
pointer on `Dialogue` (outside `Player`, never saved) lets a
keeper/Fen interaction show its established page one and then one
conditional page — no allocation, no engine rewrite. `begin_text`
clears it; `step_text` pops it only after the script's own form-feed
pages are exhausted, so a two-page script plays both pages before
the follow-up, exactly like a form feed.

## 4. Context-aware signs

`boards[]` becomes a pure selection over the same literals plus a
small number of state variants, keyed only by `Player` bytes:

- **Salt Locks** — after Clack: toll paid, gate open; the dodge page
  is kept verbatim (still useful).
- **Lamplow** — four states: neither keeper (original text), Briar
  only, Nib only, both (north gate open, stair ahead).
- **Bellwood** — three states: the original order puzzle; all three
  sung but Briar unresolved (wake her); resolved (the wood rings
  home).
- **Ink Grotto** — after the chest is looted, the sign reports the
  open chest and the Lens on the lamp; before, the original clue.
- **Wind Stair** — after Gale, the carving weathers and the stair
  climbs to the Crown; before, the sailor's words unchanged.
- **Bell Crown** — no sign, ever.
- **Glass Shoal** — the clue pages are byte-identical before the
  song and while prerequisites are unmet (always discoverable); only
  after the song is sung does the sign acknowledge it.
- **Wreck Beach** — the controls sign is evergreen, unchanged.

Signs remain read-only: opening one twice changes no byte.

## 5. Environmental visual reactions

All glints are drawn with the existing `star()` primitive from
`Player` state inside the existing room draw — no new sprite ids, no
animation timer, no second progress copy, nothing outside 320×240,
nothing over the player, footer, HUD or prompt:

| Room | Trigger | Glint |
|---|---|---|
| Wreck Beach | letter delivered | one sun star above Pip |
| Lamplow | letter delivered | sun stars above both pier lamps and above Fen |
| Bellwood | all three chimes sung | sun star on the great tree |
| Ink Grotto | chest looted (Lens taken) | sun star on the ink pool |
| Wind Stair | Gale resolved | ivory feather-star on the stair column |
| Bell Crown | Vesper resolved | sun star above the Tide Bell |
| Glass Shoal | — | unchanged: the station lights already react |

`stable_field()` learns that talking to Fen can light the harbour, so
closing his dialogue repaints the room exactly like a chest or a
chime; every other state change already repaints through its own
prompt or the post-battle full draw.

## 6. Dialogue limits and rendering safeguards

Every authored page keeps the existing contract: at most three lines
per page (the renderer stops at the third), new lines at most 30
characters (measured against the renderer's 8 px glyph advance from
x59 to the 312 px clip), form feed between pages, `begin_text`'s
255-byte page limit respected, and no runtime wrapping. A single
transient `more` pointer on `Dialogue` (outside `Player`, never
saved) lets a keeper/Pip/Fen/lamp interaction show its established
page one and then one conditional page — no allocation, no engine
rewrite; `begin_text` clears it and `step_text` pops it exactly like
a form feed.

## 7. Narrative consistency decisions

- Defeated never reads as spared; every new line obeys that.
- No ending meaning, prerequisite, priority or secret changed; no
  requirement is revealed early (the Glass Song clue stays as
  discoverable as before).
- Morrow stays optional everywhere; the five original keeper
  requirements are untouched; the letter's outcome and reward are
  untouched.
- Deliberate mysteries stay unresolved: the Tide Bell's crack, the
  war, the boats that never came back.

## 8. Tests

Nine new groups (seven check, two render) on top of Phase 16's 79,
taking the suite to **88 groups (65 check + 23 render)** and **2,916
cold paints** — all green under ASan/UBSan with
`-fno-sanitize-recover=all -no-pie`:

- `objective_matrix` — all eight rooms across states: exact text,
  stable pointer identity, ≤18 chars, never a completed mandatory
  task, never Morrow/Glass Song as required.
- `context_boards` — every state variant of every sign, fresh texts
  byte-preserved, Crown hole intact, Shoal byte-identical, signs
  read-only twice.
- `keeper_followups` — all six keepers, spared vs defeated, each
  follow-up gated on its milestone, each stone distinct, repeats
  inert.
- `pip_fen_reactions` — full letter sequence (UNSENT → CARRIED →
  DELIVERED → reward) plus Fen's later Lantern reaction.
- `lamp_discoveries` — chest and Echo pages grant once, repeat reads
  move no byte.
- `dialogue_flow` — typewriter reveal, two-page scripts, the
  conditional page popping exactly once, pause/resume mid-page, no
  inheritance into the next exchange.
- `story_readonly` — every new read path twice: no Player byte ever
  moves.
- `world_react_view` (render) — six glints on/off with their
  triggers, the delivery lighting the room on close, a full room
  round-trip with no stale or lost star, one `compare()` per
  sequence.
- `story_panels_view` (render) — every new line ≤30 chars and
  ≤249 px wide, three lines clear of the border, the letter choice's
  two halves legible and separated, `compare()` twice.

Every defect found during development got its fix and a regression
assertion in the same group (see §9 for the ones with measurable
cost).

## 9. Resource measurements

All numbers from this tree, measured on the host:

| Item | Phase 16 | Phase 17 | Phase 18 | Budget |
|---|---|---|---|---|
| release .8xp | 29,787 B | 30,574 B (sha256 `ecc1e034…`) | **30,568 B** (sha256 `31a12192…`) | ≤30,500 preferred / 31,200 hard |
| debug .8xp (uncompressed) | 58,131 B | 59,451 B (sha256 `67d2d83b…`) | **59,453 B** (sha256 `82d2c77e…`) | ≤59,500 |
| .text | 0x92EB | 0x9648 (38,472) | **0x9647** (38,471) | — |
| .rodata | 0x487D | 0x4A48 (19,016) | **0x4A4B** (19,019) | — |
| .bss | 0x17D (381) | 0x180 (384) | **0x180 (384)** | ≤381 preferred / 400 hard |
| max frame | 52 (save_write) | 52 (save_write) | **52 (save_write)** | ≤52 hard |
| groups | 79 (58+21) | 88 (65+23) | **100 (76+24)** | ≥96 |
| cold paints | 2,854 | 2,916 | **2,922** | — |
| fanalyzer | 15 files × O1,O2 | 15 files × O1,O2 clean | **16 files × O1,O2 clean** | clean |

Release sits 74 B over the preferred line and 626 B under the hard
cap; the overage is the state boards, the six follow-ups, the six
stones and the glint table — the phase's deliverables. Debug sits
49 B under its cap. `.bss` carries the one transient `more` pointer
(+3 over preferred, 16 under hard).

Defects fixed on the way, each with a regression in the groups above:

1. `paint()`'s TALK rewind did not restore `letter`, so a cold full
   repaint after a delivery disagreed with the incremental
   box-copy — one `state->p.letter` line, pinned by every
   `compare()` that closes a delivery.
2. `step_text()` popped `more` before the script's own form-feed
   pages — the Shell reward was skipped for Fen's delivery; the pop
   now happens only at the true end (and the stash across an
   authored page keeps `begin_text`'s clearing semantics), pinned by
   `dialogue_flow`.
3. `begin_text()` clearing `more` on every page would have swallowed
   a pending follow-up mid-script — preserved across authored pages
   only.
4. PIP, FEN and BELL already carry feature()'s generic shine star;
   the first glint implementation drew on top of it (invisible
   delta) — reactions moved to y-14, pinned by `world_react_view`'s
   on/off counts.
5. The Grotto pool glint lost its progress gate when the selector
   became a table — restored as `pos && cache bit`, pinned by the
   Grotto off/on pair.
6. A background pebble shares Pip's star box — the Beach assertion
   counts the delta instead of one pixel.
7. New lines over 30 characters (five of them) — rewritten; the
   width list in `story_panels_view` fails if any returns.

## 10. Hardware and emulator limitations

All results are **host** results (Linux gcc, fake GraphX/KeypadC
FileIOC, ASan/UBSan). Native programs are compiled with the pinned
CEdev v13.0 toolchain (`ez80-clang` SHA-256 `48be1659…`) and pass
`tools/verify.py`; compilation is not execution. **No CEmu run and no
physical calculator test was performed** (no permitted TI-OS ROM, no
Qt for the CEmu GUI; no ROM was downloaded). Keypad hardware, VAT,
USB and on-device timing are **NOT TESTED**. Host, native, emulator
and hardware results are never mixed.
