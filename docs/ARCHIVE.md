# The ending archive (introduced in SoulFallCE 6.2, fifth bit added in 8.2, sixth bit added in 11.2, seventh bit added in 14.2)

SoulFallCE remembers which of the endings you have seen — **seven** since
14.2 (`CHORUS`, `ECHO`, `SILENCE`, `WATCH`, the hidden `REMEMBRANCE`,
the secret `DAYBREAK` and `TIDELIGHT`) —
across **new games, restarts and checkpoint loads**. The archive is a
separate mechanism from the player checkpoint: it never stores progress,
never unlocks a route by itself and cannot restore a game. Nothing in it
is written into `SFCEVA`/`SFCEVB`, and `sizeof(Player)` stays exactly
12 bytes with the save format unchanged at version 1 — checkpoints from
1.0 through 7.2 load exactly as before (the echo bits added to byte 8
in 8.2 live in the checkpoint, not here).

**The archive is not a checkpoint.** It records only "this ending
happened". Your save, your inventory and your keepers are untouched by
everything below, and losing the archive never costs you progress.

**Phase 12 note — endings read five story keepers.** Version 12.2 adds
Morrow as an *optional* sixth keeper; every rule below (and the archive
itself) evaluates `cleared`/`spared` through `STORY_KEEPERS` — bits
0..4, Clack through Vesper. Morrow's bit can be set or unset without
moving any older ending decision, `daybreak_ready`'s five conditions
are untouched, and the archive has **no Morrow bit** — only the ending
itself is recorded (bit 6 = TIDELIGHT since 14.2; `ARCHIVE_VALID_MASK`
is now `0x7f`).

## Unlock rules

- Finishing a run records its ending **at the final Tide Bell choice**,
  before the ending screen appears: the row you pick on that choice
  decides the ending, and the bit is written to storage first. The
  decision order (14.2) is: **Stay always gives `WATCH`**; otherwise,
  when all seven preconditions of the seventh ending hold (the five
  below **plus** Morrow spared and the Glass Song found — see
  [TIDELIGHT.md](TIDELIGHT.md)), **`TIDELIGHT`**; otherwise, when all
  five preconditions of the sixth ending hold (every story
  keeper spared, all three memory Echoes, all four caches, the letter
  delivered and the chimes at three — see [DAYBREAK.md](DAYBREAK.md)),
  **`DAYBREAK`**; otherwise all three memory echoes held **and** every
  story keeper spared gives **`REMEMBRANCE`**; otherwise all five
  story keepers spared gives `CHORUS`; none spared gives `SILENCE`; the
  remainder gives `ECHO`. The original four conditions are untouched — a peaceful run
  with no echoes still ends in CHORUS, and REMEMBRANCE stays reachable
  by missing any single DAYBREAK condition.
- Each ending has one bit: `CHORUS` = bit 0, `ECHO` = bit 1,
  `SILENCE` = bit 2, `WATCH` = bit 3, **`REMEMBRANCE` = bit 4** (added
  in 8.2), **`DAYBREAK` = bit 5** (added in 11.2), **`TIDELIGHT` = bit 6**
  (added in 14.2). Bits only ever turn
  on; no gameplay, no option and no failure path can clear them.
  `archive_record()` accepts ids 0–6 and rejects anything ≥ 7
  (`ENDING_COUNT`) **without writing**; bit 7 is invalid on
  read. A failed write of any ending — `REMEMBRANCE`, `DAYBREAK` or
  `TIDELIGHT` —
  sets no bit, so the ending screen can offer the `DEL` retry without
  ever falsely claiming success.
- The write is verified (the record is read back and compared) before
  the game reports success. If it fails, **no bit is set in memory**,
  the ending screen shows `Archive save failed - DEL: retry`, and `DEL`
  retries in place. `2nd`/`ENTER` or `CLEAR` leaves the screen without
  ever claiming the ending was archived. A retry that succeeds updates
  the archive state immediately.
- No player checkpoint is written as a side effect: the archive
  failure paths and the ending itself never call the save writer.

## The Endings gallery

The title menu has six rows — New Game, Continue, Options, Credits,
Engine test, **Endings** — and the Endings row needs no save at all: it
opens on a fresh calculator with zero checkpoints.

- The row label reads `Endings n/7` from the verified archive mask
  (all seven bits), or `Endings n/a` when the archive cannot be trusted
  (damaged or an I/O error), never a misleading `0/7`.
- Inside, seven rows (`CHORUS`, `ECHO`, `SILENCE`, `NIGHT WATCH`,
  `REMEMBRANCE`, `DAYBREAK`, `TIDELIGHT`) are navigable with the arrows
  whether or not they are unlocked, with the cursor wrapping `7 → 1`
  and back; `last_row` and the archived-row validation know about row 7
  (`TIDELIGHT`). Locked rows are drawn
  dim and **cannot be opened**: `2nd`/`ENTER` shows `Not yet discovered`,
  or the archive's own message when the archive itself is damaged or
  unavailable. The locked-row notice sits below the last row (band at
  y178, text at y179), clear of every row bar and the panel frame.
- An unlocked row opens the **archived view**: the original ending
  title, its two lines and the neutral art. It is strictly read-only —
  it never shows the live letter state or the live spared statistics,
  never writes anything, and `DEL`, `2nd`/`ENTER` or `CLEAR` returns to
  the same gallery row. From there `DEL`/`CLEAR` returns to the title
  with the Endings row selected. The REMEMBRANCE and DAYBREAK archived
  views are the same neutral compositions as their live views with the
  `From the archive` caption instead of the live `Voices: n / 5`
  (or TIDELIGHT's `Voices: 6 / 6`) line
  and no failure band — live and archived differ only where the spec
  allows.
- The gallery holds no player state: opening it, moving through it and
  leaving it change zero bytes of `Player`.

## Storage: two auto-created AppVars

The archive lives in its own two AppVars, **`SFCETA`** and
**`SFCETB`**, created automatically the first time an ending is
recorded. They are never part of the install ZIP, need no transfer, and
sit entirely apart from the checkpoint pair `SFCEVA`/`SFCEVB`. Each is
one **7-byte record**:

| Offset | Size | Meaning |
| --- | --- | --- |
| 0 | 1 | Magic `'S'` |
| 1 | 1 | Magic `'E'` |
| 2 | 1 | Format version, currently `1` |
| 3 | 1 | Sequence number, 0–255 |
| 4 | 1 | Ending mask, low seven bits (`0x0f` → `0x1f` in 8.2 → `0x3f` in 11.2 → `0x7f` in 14.2); bit 7 invalid |
| 5 | 2 | CRC-16/CCITT, little-endian |

The CRC uses the same parameters as the player checkpoint (poly
`0x1021`, initial value `0xFFFF`) over bytes 0–4 only. The two copies
alternate: every record writes to the copy that is *not* the newest
valid one, so a good record is never truncated before its replacement
is verified. The sequence advances modulo 256 (`255 → 0`) and copies
are ordered by that sequence.

## Recovery and failure rules

- **Both copies valid:** the newer sequence wins → `READY`.
- **One valid, one missing or damaged:** the valid mask is used
  (`RECOVERED`) and the next successful record repairs the weak copy.
- **Both damaged:** `DAMAGED`. The archive fails closed — no write, no
  silent reset, no "start over" path. Unlocks you cannot read stay
  unread; the checkpoint is unaffected.
- **Ambiguous ordering** (equal sequences with different masks, or
  sequences exactly 128 apart): treated as unsafe. The loader reports
  an I/O error but exposes the **union** of both masks — unlock bits
  only grow, so the union is still truthful — and the writer refuses to
  choose a copy until the next clean write.
- **Any uncertain I/O** (failed open, size query, read or short write)
  is reported as an I/O error, **never as a missing archive**, and a
  failed write never reports success. The caller's mask is only updated
  on verified success.
- Bad magic, wrong version, wrong length, unsupported mask bits
  (anything outside `0x7f` — bit 7) or a broken
  CRC mark that copy damaged; a zero-length copy is damaged, not
  absent. Old four-ending records (mask ≤ `0x0f`), five-ending
  records from 8.2–10.2 (mask `0x1f`) and six-ending records from
  11.2–13.2 (mask `0x3f`) load unchanged with no migration.

**Phase 18 (16.4):** the player checkpoint now follows these exact
rules too — an uncertain read is reported as an I/O error (never
`DAMAGED`), a write fails closed before touching storage, and only a
verified `READY`/`RECOVERED` record is ever decoded into the Player.
No byte of either record changed; the full audit, the failure matrix
and the restart simulations are in
[SAVE_RELIABILITY.md](SAVE_RELIABILITY.md).

## Why the save format stays version 1

The archive deliberately lives outside the checkpoint record: adding it
to `SFCEVA`/`SFCEVB` would change the 18-byte record, invalidate every
existing save and mix two unrelated lifetimes (one run versus all
runs). Keeping `Player` at 12 bytes and the save at version 1 means
1.0–5.2 checkpoints and the new archive can never corrupt each other,
and deleting `SFCETA`/`SFCETB` (or all RAM) simply returns the gallery
to `Endings 0/7` without touching a save.

## Backups

Neither AppVar contains save data, so backing them up is optional: they
only record which endings you have seen. If you clear RAM, both copies
and the checkpoint are cleared together; if you back up your saves,
copying `SFCETA`/`SFCETB` along with them keeps your gallery across
machines. Nothing in the archive is written to Archive storage
automatically — like the checkpoint, new writes go to RAM.
