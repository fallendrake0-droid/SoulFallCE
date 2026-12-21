"""Build an offline player ZIP from bin/SOULFALLCE.8xp and unpacked CE libraries."""

import argparse
from hashlib import sha256
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

from verify import VERSION, program


# Unmodified v15.0 AppVars. Don't accidentally package other calculator files,
# old libraries, the .8xg group (problematic on ChromeOS), or a local save.
LIBRARIES = {
    "libload.8xv": "d29c934206a42b1f2865144ca05e28c5bf9e78fc4275c59f2cf2692beeb125cc",
    "graphx.8xv": "ff2042adf537cddf08f63941d5f117d7bbe720d5cd91bb8da0d254fe1a005a94",
    "keypadc.8xv": "4ecc0c7bedaa1ea8e4c6f7dd7667445668fe8b00998864880f3b6ce1b47396ef",
    "fileioc.8xv": "b56335a48ba81388800f1991e7fb73e7f15220e4d52040fda524a3fd6223c97e",
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("clibs", type=Path, help="folder of CE Programming v15.0 .8xv files")
    parser.add_argument("output", type=Path, help="destination .zip")
    args = parser.parse_args()
    if args.output.suffix != ".zip":
        parser.error("output must be a .zip file")

    files = {"SOULFALLCE.8xp": program()}
    for name, digest in LIBRARIES.items():
        path = args.clibs / name
        if not path.is_file():
            parser.error(f"missing {path}; specify the extracted clibs directory")
        data = path.read_bytes()
        if sha256(data).hexdigest() != digest:
            parser.error(f"{path} does not match the v15.0 release")
        files["libraries/" + name] = data
    files["SHA256SUMS"] = "".join(
        f"{sha256(data).hexdigest()}  {name}\n" for name, data in files.items()
    ).encode("ascii")

    # Include the relinkable game, not the compiler, ROM or temporary build tree.
    for pattern in ("Makefile", "VERSION", "tools/ce.mk", "tools/verify.py",
                    "icon.png", "autotest.json", "src/*.[ch]",
                    "tests/*.[ch]", "tests/fakes/*.h", "tests/check.mk"):
        paths = sorted(Path().glob(pattern))
        if not paths:
            parser.error(f"missing source input: {pattern}")
        for path in paths:
            files["source/" + path.as_posix()] = path.read_bytes()
    files["INSTALL.txt"] = Path("docs/INSTALL.txt").read_bytes()
    if not files["INSTALL.txt"].split(b"\n", 1)[0].endswith(f"Version {VERSION}".encode("ascii")):
        parser.error("docs/INSTALL.txt version does not match VERSION")
    # The movement report travels with the game: facing, walk cycle and
    # diagonal rules are part of playing it.
    files["docs/MOVEMENT.md"] = Path("docs/MOVEMENT.md").read_bytes()
    files["docs/MAP.md"] = Path("docs/MAP.md").read_bytes()
    files["docs/ARCHIVE.md"] = Path("docs/ARCHIVE.md").read_bytes()
    files["docs/JOURNAL.md"] = Path("docs/JOURNAL.md").read_bytes()
    # Phase 8: the echoes report documents the fragments, the fifth
    # ending and the save/archive compatibility rules.
    files["docs/ECHOES.md"] = Path("docs/ECHOES.md").read_bytes()
    # Phase 9: the difficulty report documents the three Tide modes.
    files["docs/DIFFICULTY.md"] = Path("docs/DIFFICULTY.md").read_bytes()
    files["docs/CHARMS.md"] = Path("docs/CHARMS.md").read_bytes()
    # Phase 11: the Daybreak report documents the sixth ending, its
    # unlock rule, the priority table and the six-bit archive.
    files["docs/DAYBREAK.md"] = Path("docs/DAYBREAK.md").read_bytes()
    # Phase 12: the Shoal report documents the optional eighth room,
    # the sixth keeper and the story-mask rule for the endings.
    files["docs/SHOAL.md"] = Path("docs/SHOAL.md").read_bytes()
    # Phase 13: the Resonance report documents the Glass Song puzzle,
    # its transient sequence and the permanent bit-7 reward.
    files["docs/RESONANCE.md"] = Path("docs/RESONANCE.md").read_bytes()
    # Phase 14: the Tidelight report documents the seventh ending, its
    # seven conditions, the seven-row gallery and the seven-bit archive.
    files["docs/TIDELIGHT.md"] = Path("docs/TIDELIGHT.md").read_bytes()
    files["docs/PLAYTEST_AUDIT.md"] = Path("docs/PLAYTEST_AUDIT.md").read_bytes()
    # Phase 16: the combat report documents the audit, the six
    # encounters, the seven patterns and the balance tables.
    files["docs/COMBAT.md"] = Path("docs/COMBAT.md").read_bytes()
    # Phase 17: the world and story report documents the audit, the
    # reaction rules, the signs, the glints, the dialogue limits and
    # the measurements.
    files["docs/STORY_WORLD.md"] = Path("docs/STORY_WORLD.md").read_bytes()
    # Phase 18: the save-reliability report documents the checkpoint
    # and archive write protocols, the failure matrix and the
    # restart-recovery simulations.
    files["docs/SAVE_RELIABILITY.md"] = Path("docs/SAVE_RELIABILITY.md").read_bytes()
    # Phase 19: the optimisation report documents the profile-first
    # method, the ground-fill change, the rejected candidates and the
    # hardware-readiness audit.
    files["docs/OPTIMISATION.md"] = Path("docs/OPTIMISATION.md").read_bytes()
    for name in ("NOTICE", "convbin", "GPL-3.0", "LGPL-3.0"):
        path = Path("licenses", name + ".txt")
        files[path.as_posix()] = path.read_bytes()

    args.output.parent.mkdir(exist_ok=True, parents=True)
    with ZipFile(args.output, "w") as archive:
        for name, data in files.items():
            # Fixed ZIP timestamps and permissions keep repeated builds identical.
            info = ZipInfo(name)
            info.create_system = 3
            info.external_attr = 0o100644 << 16
            archive.writestr(info, data, compress_type=ZIP_DEFLATED)
    print(f"{args.output}: {len(files)} files; send only SOULFALLCE.8xp and the four .8xv files")


if __name__ == "__main__":
    main()
