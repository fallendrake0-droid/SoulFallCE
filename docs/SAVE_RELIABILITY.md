# Save reliability (Phase 18)

SoulFallCE stores two independent files: the twelve-byte player
checkpoint in `SFCEVA`/`SFCEVB` (18-byte records, format 1) and the
ending archive in `SFCETA`/`SFCETB` (7-byte records, format 1). This
document is the Phase 18 audit of both writers: what each operation
sequence does, how failures are classified, what the tests now prove,
and what the user sees. **No persistent format changed in Phase 18** —
every byte on disk is identical to 16.3, `sizeof(Player)` is still 12,
and no save field, AppVar or third checkpoint was added.

## Statuses, and who may read what

| Status | Checkpoint (`save_load`) | Archive (`archive_load`) |
| --- | --- | --- |
| `MISSING` | both copies absent — `MISSING`, output untouched | `ARCHIVE_MISSING`, mask 0 |
| `READY` | both copies whole (newest + a verified older copy) — decodes | `ARCHIVE_READY` — both records whole |
| `RECOVERED` | one whole copy, the other absent/damaged — decodes the newest verified copy, refuses writes until repaired | `ARCHIVE_RECOVERED` — one whole copy; reads work, the next record repairs |
| `DAMAGED` | records exist but none verifies — never decodes, `save_write` refuses | `ARCHIVE_DAMAGED`, mask 0, refuses to record |
| I/O failure | `READ_FAILED` → **`IO_ERROR`** — never decodes, never claimed as `DAMAGED` | `ARCHIVE_IO_ERROR`, mask 0 (or the union when the ordering is ambiguous) |

`save_usable(state)` is the single gate for "there is a Player here":
only `READY` and `RECOVERED` pass it. Every decode in `save.c` goes
through it (Phase 18: `save_load` returns `IO_ERROR` before any decode
when the read is uncertain), the title lights **Continue** only for
usable states, and `title_step` only loads through the same gate —
Continue can never hand the engine bytes it has not verified.

The ending archive is read-only for the Player: `archive_load` fills a
mask, never touches `game.p`, `game.save_state` or the checkpoint, and
an archive failure never blocks a checkpoint write (and vice versa —
`checkpoint_archive_independence` proves both directions byte for
byte).

## The write protocol (audited, unchanged)

**Checkpoint.** `save_write` validates first (`valid()` — every story
rule in `save.c`), then reads both copies through `latest()`:

- A `READ_FAILED` on either copy while a write is requested fails
  closed before anything is opened — no truncation on I/O evidence.
- The payload's serial is `previous + 1` when a usable copy exists,
  `0` when storage was empty or both copies were unusable.
- Identical payload on a `READY` state returns true without writing
  (a recovered state still writes, to repair the other copy).
- One record is written per call, to the *target* slot: the missing
  slot when one is missing, otherwise the slot that is not the newest.
  Alternating calls keep one newest copy plus one whole older copy, so
  a crash between any two calls always leaves a readable record.
- The write is verified by reading the slot back byte for byte before
  `save_write` reports success; a short or torn write reports failure
  and the older copy still answers.

**Archive.** `archive_record` mirrors the same shape: ambiguity (equal
sequences with different masks, or a distance of exactly 128) fails
closed with the union of both masks and refuses to write; `READ_FAILED`
or `ARCHIVE_DAMAGED` refuse; a successful record grows the mask
(`mask |= bit`) — unlock bits only ever grow — and is verified by a
read-back.

**Truncation.** The fake FileIOC simulates `"w"` as an open-truncate:
`write_len = 0` leaves a zero-length slot (the "opened, truncated,
then died" window), `write_len = k < record` leaves a torn record.
Both are classified by size: a wrong-size record is `DAMAGED`
(deterministic, repairable by the next write), an unreadable handle is
`READ_FAILED` (uncertain, refused until the I/O recovers). The
`"w"`-truncation two-slot protocol means the survivor of any such
crash is the *previous* record, never a half-written one.

## Sequence ordering (the audited rules)

- **Equal sequences, different masks (archive):** ambiguous — report
  `ARCHIVE_IO_ERROR` with the union of both masks (unlock bits only
  grow, so the union is truthful), refuse to write.
- **Distance exactly 128:** same — ambiguous by modular arithmetic,
  refuse.
- **Every other difference:** normal mod-256 order; a larger difference
  than 128 wraps backwards (a fresh slot 0 outranks a stale 127).
- **Checkpoint `READ_FAILED` policy (Phase 18 fix, mirrors the
  archive):** with a write requested, any uncertain read fails closed;
  for a read-only call, an uncertain read fails closed unless the other
  copy is verified `READY` — then the state is `RECOVERED` (one good
  copy is enough to read), and only when *nothing* is usable does it
  become `READ_FAILED` → `IO_ERROR`. `DAMAGED` is never claimed on I/O
  evidence alone.

## Restart recovery (simulated in `restart_recovery`)

Every step is separated by `game_init()` — a cold boot — and each
scenario ends with a successful next save:

1. **Clean return:** `save_write` returned, then everything died →
   `READY` on boot.
2. **Older copy unreadable:** newest answers (`RECOVERED`), writes are
   refused while the I/O is broken, first good save restores a clean
   pair.
3. **Death inside the first open (truncate, no payload):** target
   empty, survivor whole → `RECOVERED`, next save repairs.
4. **Torn first copy:** same recovery, byte for byte.
5. **Archive through the same deaths:** one whole copy reads as
   `ARCHIVE_RECOVERED`, the next record repairs to `ARCHIVE_READY`.
6. **Empty machine:** `MISSING` / `ARCHIVE_MISSING`, first save of the
   new game lands.

## Failure injection (the extended harness)

`tests/test_save.c` fakes FileIOC with deterministic, per-slot,
per-operation faults: `fail_open_slots` (`"w"` opens only),
`fail_ro_slots` (`"r"` opens only), `fail_read_slots`,
`fail_size` (per handle), `fail_lookup`, `fail_close_slots` (read
closes), `fail_wclose_slots` (write closes, only after a write-open),
plus `fail_read`/`fail_close` globals, `low_ram`, `short_write` and
`torn_write`/`write_len` for exact torn lengths. `harness_selftest`
pins that each fault actually fires — a test may not pass because the
mock silently failed to inject the fault.

`slot_failure_matrix` walks all four slots through open/read/size/close
failures and asserts: truthful statuses, no write ever proceeds on I/O
evidence (`writes` unchanged, no handle left open), the other pair's
bytes untouched, and write-open masks that bite only the slot they
name and only when that slot is the target.

## Validation sweep

`player_validation_sweep` pushes **all 256 values of every Player
field** through `save_write` against hand-pinned expectations derived
from the story rules (HP range, standable coordinates, the early-game
gate, Briar's chime, the branch keepers, Gale/Vesper/Morrow ordering,
the Glass Song resonance, charm unlocks, item caps) — plus combinations
that are individually legal but impossible together, and a handcrafted
mid-game record with a correct CRC that must load. A wrong checksum is
never the reason a value is rejected, and valid bytes are never
blanket-rejected.

## What the user sees (Phase 18 UI)

- The title's hint line (y76) is passive: `Save damaged` /
  `Backup found` / `Save unreadable` in PEACH when storage says so, the
  version line in LILAC otherwise. It never demands an action and never
  claims "No save yet" — that message appears only when Continue is
  pressed on a genuinely empty machine.
- **Continue** lights (IVORY) only for `READY`/`RECOVERED`; it reads
  dim (HAZE) for `MISSING`, `DAMAGED` and `IO_ERROR`, and pressing it
  in those states never loads anything.

## Verification status

- 100 test groups green (88 preserved from 16.3, 12 new in Phase 18),
  2,922 cold paints, AddressSanitizer + UndefinedBehaviorSanitizer
  clean.
- GCC `-fanalyzer` clean at `-O1` and `-O2` on every host-compilable
  translation unit — 16 files × 2 optimization levels, 32 runs, zero
  diagnostics (`main.c` is excluded by its eZ80 ABI static assert, as
  always; this is a superset of the established 15-file list).
- `make release` sizes within budget (release ≤ 31,200, debug ≤ 59,500,
  `.bss` ≤ 400, frame ≤ 52).
- **Hardware / emulator: NOT TESTED.** Phase 18 ran in the native
  host harness only; no calculator or emulator was involved.
