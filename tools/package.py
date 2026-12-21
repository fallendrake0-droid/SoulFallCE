"""Build an offline player ZIP from bin/SOULFALLCE.8xp and unpacked CE libraries."""

import argparse
from hashlib import sha256
from json import dumps
from pathlib import Path
from subprocess import run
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
    for pattern in ("Makefile", "VERSION", "tools/*.py", "tools/ce.mk",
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
    # Every Markdown report and guide travels with the game (sorted
    # for deterministic archives): movement, map, archive, journal,
    # echoes, difficulty, charms, the ending reports, the audits,
    # reliability, optimisation and the final-release set.
    for path in sorted(Path("docs").glob("*.md")):
        files[path.as_posix()] = path.read_bytes()
    files["CHANGELOG.md"] = Path("CHANGELOG.md").read_bytes()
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

    # Phase 20: publish the ZIP's own SHA-256 sidecar and a
    # machine-readable manifest next to it. Every value is measured
    # from the bytes just written; nothing is guessed.
    zip_bytes = args.output.read_bytes()
    zip_digest = sha256(zip_bytes).hexdigest()
    sidecar = args.output.with_suffix(args.output.suffix + ".sha256")
    sidecar.write_text(f"{zip_digest}  {args.output.name}\n", encoding="ascii")

    def _git(*argv):
        proc = run(["git", *argv], capture_output=True, text=True)
        return proc.stdout.strip() if proc.returncode == 0 else None

    debug_path = Path("bin/debug/SOULFALLCE.8xp")
    test_groups = cold_paints = None
    binaries = [b for b in (Path("build/check"), Path("build/check-render"))
                if b.is_file()]
    if binaries:
        groups = 0
        paints = None
        for binary in binaries:
            proc = run([str(binary)], capture_output=True, text=True)
            if proc.returncode != 0:
                groups = -1
                break
            groups += sum(1 for line in proc.stdout.splitlines()
                          if line.startswith("ok:"))
            for line in proc.stdout.splitlines():
                if "cold paints" in line:
                    paints = int(line.split(";")[-1].split()[0])
        if groups >= 0:
            test_groups, cold_paints = groups, paints
    manifest = {
        "name": "SoulFallCE",
        "version": VERSION,
        "release_status": "final",
        "target_hardware": "TI-84 Plus CE",
        "target_os": "5.3.6.0022",
        "architecture": "eZ80",
        "language": "C11",
        "toolchain": "CEdev v13.0",
        "runtime_libraries": "CE Libraries v15.0",
        "program": "SOULFALLCE.8xp",
        "program_size": len(files["SOULFALLCE.8xp"]),
        "program_sha256": sha256(files["SOULFALLCE.8xp"]).hexdigest(),
        "debug_size": debug_path.stat().st_size if debug_path.is_file() else None,
        "debug_sha256": sha256(debug_path.read_bytes()).hexdigest()
                        if debug_path.is_file() else None,
        "player_package": args.output.name,
        "player_package_size": len(zip_bytes),
        "player_package_sha256": zip_digest,
        "libraries": {name: sha256(data).hexdigest()
                      for name, data in files.items()
                      if name.startswith("libraries/")},
        "save_format": 1,
        "archive_format": 1,
        "source_revision": _git("rev-parse", "HEAD"),
        "tests": {"groups": test_groups, "cold_paints": cold_paints},
        "build_verification": "tools/verify.py release and debug",
        "hardware_verification": "not_performed (no calculator, CEmu or TI-OS ROM "
                                 "in the release environment; four autotest.json "
                                 "CRCs remain UNVERIFIED)",
        "zip_sha256_sidecar": sidecar.name,
    }
    manifest_path = args.output.with_suffix(".json")
    manifest_path.write_text(dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(f"{sidecar.name}: {zip_digest}")
    print(f"{manifest_path.name}: manifest written"
          + ("" if test_groups is not None else " (run `make test` first for test totals)"))


if __name__ == "__main__":
    main()
