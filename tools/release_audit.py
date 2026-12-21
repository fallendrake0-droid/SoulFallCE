"""Audit the packaged SoulFallCE release: versions, ZIP, checksums,
manifest, documentation links and safety. Host-only, deterministic,
standard library only.

This validates the release *package*, not gameplay execution. It never
claims the program was run on a calculator or emulator.
"""

import sys
from hashlib import sha256
from json import loads
from pathlib import Path
from re import compile as regex
from subprocess import run
from zipfile import ZipFile

sys.path.insert(0, str(Path(__file__).resolve().parent))
from package import LIBRARIES  # pinned library hashes

ROOT = Path(__file__).resolve().parent.parent
failures = []
checks = 0


def check(ok, label, detail=""):
    global checks
    checks += 1
    if ok:
        print(f"[ok] {label}" + (f" — {detail}" if detail else ""))
    else:
        print(f"[FAIL] {label}" + (f" — {detail}" if detail else ""))
        failures.append(label)


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


def main():
    version = read("VERSION").strip()
    zip_path = ROOT / "release" / f"SoulFallCE-{version}.zip"
    sidecar = ROOT / "release" / f"SoulFallCE-{version}.zip.sha256"
    manifest_path = ROOT / "release" / f"SoulFallCE-{version}.json"

    # --- version consistency across the release surface ---
    check(regex(r"^\d+\.\d+$").match(version) is not None,
          "VERSION is a plain major.minor line", version)
    check(f"Version {version}" in read("docs/INSTALL.txt").splitlines()[0],
          "docs/INSTALL.txt header version", version)
    check(read("docs/BUILD.md").splitlines()[0] == f"# Building SoulFallCE {version}",
          "docs/BUILD.md title version")
    check(f"Download SoulFallCE {version}" in read("README.md"),
          "README download link version")
    check(read("docs/ENGINE.md").splitlines()[0].startswith(f"# SoulFallCE {version}"),
          "docs/ENGINE.md title version")

    # --- required artifacts ---
    release_bin = ROOT / "bin" / "SOULFALLCE.8xp"
    debug_bin = ROOT / "bin" / "debug" / "SOULFALLCE.8xp"
    check(release_bin.is_file(), "release binary exists")
    check(debug_bin.is_file(), "debug binary exists")
    check(zip_path.is_file(), "player ZIP exists", zip_path.name)
    check(sidecar.is_file(), "SHA-256 sidecar exists")
    check(manifest_path.is_file(), "release manifest exists")

    # --- embedded program version (tools/verify.py is authoritative) ---
    for args, label in ((["python3", "tools/verify.py"], "release .8xp verified"),
                        (["python3", "tools/verify.py", "--debug"], "debug .8xp verified")):
        proc = run(args, cwd=ROOT, capture_output=True, text=True)
        check(proc.returncode == 0 and f"SoulFallCE {version}" in proc.stdout,
              label, (proc.stdout + proc.stderr).strip().splitlines()[-1]
              if (proc.stdout or proc.stderr) else "no output")

    if not zip_path.is_file():
        print("ZIP missing — package first: "
              "python3 tools/package.py build/libraries " + f"release/SoulFallCE-{version}.zip")
        return 1

    zip_bytes = zip_path.read_bytes()
    zip_digest = sha256(zip_bytes).hexdigest()

    # --- sidecar ---
    sidecar_fields = sidecar.read_text(encoding="ascii").split()
    check(sidecar_fields and sidecar_fields[0] == zip_digest,
          "sidecar matches ZIP sha256", zip_digest[:16] + "…")

    # --- ZIP integrity, duplicates, safety ---
    with ZipFile(zip_path) as zf:
        names = zf.namelist()
        check(zf.testzip() is None, "ZIP CRC integrity")
        check(len(names) == len(set(names)), "no duplicate ZIP paths",
              f"{len(names)} entries")
        check(all(not n.startswith("/") and ".." not in n.split("/") for n in names),
              "no absolute or parent-traversal paths")

        required = [
            "SOULFALLCE.8xp", "SHA256SUMS", "INSTALL.txt", "CHANGELOG.md",
            *[f"libraries/{n}" for n in LIBRARIES],
            "source/Makefile", "source/VERSION", "source/icon.png",
            "source/autotest.json", "source/tests/check.mk",
            "source/tests/test_render.c", "source/tests/fakes/time.h",
            "source/src/main.c", "source/src/save.c", "source/tools/package.py",
            "source/tools/verify.py", "source/tools/ce.mk",
            "docs/FINAL_RELEASE.md", "docs/RELEASE_NOTES.md",
            "docs/RELEASE_AUDIT.md", "docs/TROUBLESHOOTING.md",
            "docs/COMPATIBILITY.md", "docs/PROJECT_HANDOVER.md",
            "docs/OPTIMISATION.md", "docs/SAVE_RELIABILITY.md",
            "docs/BUILD.md", "docs/ENGINE.md", "docs/GRAPHICS.md",
            "licenses/NOTICE.txt", "licenses/GPL-3.0.txt",
            "licenses/LGPL-3.0.txt", "licenses/convbin.txt",
        ]
        missing = [m for m in required if m not in names]
        check(not missing, "all required ZIP members present",
              f"{len(required)} required" if not missing else f"missing {missing}")

        forbidden_suffixes = (".rom", ".8xg", ".bin", ".map", ".debug", ".tar", ".gz")
        forbidden_names = ("SFCEVA", "SFCEVB", "SFCETA", "SFCETB")
        bad = [n for n in names
               if n.lower().endswith(forbidden_suffixes)
               or Path(n).name in forbidden_names
               or n.lower().endswith(".8xp") and n != "SOULFALLCE.8xp"]
        check(not bad, "no ROMs, saves, build intermediates or extra programs",
              "" if not bad else f"found {bad}")

        # --- embedded SHA256SUMS ---
        sums = {}
        for line in zf.read("SHA256SUMS").decode("ascii").splitlines():
            digest, name = line.split("  ", 1)
            sums[name] = digest
        bad_sums = [n for n, d in sums.items()
                    if n not in names or sha256(zf.read(n)).hexdigest() != d]
        check(not bad_sums and "SOULFALLCE.8xp" in sums,
              "internal SHA256SUMS verifies for every listed member",
              f"{len(sums)} entries" if not bad_sums else f"bad {bad_sums}")

        # --- pinned library hashes ---
        wrong = [n for n, want in LIBRARIES.items()
                 if sha256(zf.read(f"libraries/{n}")).hexdigest() != want]
        check(not wrong, "library hashes match the pinned CE v15.0 values")

        # --- program bytes vs sidecar-less record ---
        program_bytes = zf.read("SOULFALLCE.8xp")
        check(len(program_bytes) == release_bin.stat().st_size
              and sha256(program_bytes).hexdigest()
              == sha256(release_bin.read_bytes()).hexdigest(),
              "ZIP program is byte-identical to the built release")

    # --- manifest ---
    if manifest_path.is_file():
        manifest = loads(manifest_path.read_text(encoding="utf-8"))
        check(manifest.get("version") == version, "manifest version", version)
        check(manifest.get("player_package_sha256") == zip_digest,
              "manifest ZIP sha256 matches")
        check(manifest.get("player_package_size") == len(zip_bytes),
              "manifest ZIP size matches")
        check(manifest.get("program_sha256") == sha256(program_bytes).hexdigest()
              and manifest.get("program_size") == len(program_bytes),
              "manifest program size/sha match the packaged bytes")
        check(manifest.get("debug_sha256") == sha256(debug_bin.read_bytes()).hexdigest()
              and manifest.get("debug_size") == debug_bin.stat().st_size,
              "manifest debug size/sha match bin/debug")
        check(manifest.get("save_format") == 1 and manifest.get("archive_format") == 1,
              "manifest save/archive format = 1 (frozen)")
        tests = manifest.get("tests") or {}
        check(tests.get("groups") == 100 and tests.get("cold_paints") == 2922,
              "manifest records the full test suite",
              f"groups={tests.get('groups')} cold_paints={tests.get('cold_paints')}")
        head = run(["git", "rev-parse", "HEAD"], cwd=ROOT,
                   capture_output=True, text=True).stdout.strip()
        revision = manifest.get("source_revision") or ""
        in_history = bool(head) and (
            revision == head
            or run(["git", "merge-base", "--is-ancestor", revision, head],
                   cwd=ROOT).returncode == 0)
        if head:
            check(in_history,
                  "manifest source revision is HEAD or an ancestor of it",
                  revision[:12])
        hw = manifest.get("hardware_verification", "")
        check(hw.startswith("not_performed"),
              "manifest states hardware verification honestly", hw[:60])

    # --- autotest placeholders must stay marked ---
    autotest = loads(read("autotest.json"))
    placeholders = [k for k, v in autotest["hashes"].items()
                    if "00000000" in v.get("expected_CRCs", [])]
    unmarked = [k for k in placeholders
                if "UNVERIFIED" not in autotest["hashes"][k].get("description", "")]
    check(not unmarked, "placeholder CRCs remain marked UNVERIFIED",
          f"{len(placeholders)} placeholders: {', '.join(placeholders) or 'none'}")
    eight = "eight nodes" in autotest["hashes"]["map"]["description"]
    check(eight, "map description says eight nodes")

    # --- documentation links ---
    broken = []
    md_files = [ROOT / "README.md", ROOT / "CHANGELOG.md"]
    md_files += sorted((ROOT / "docs").glob("*.md"))
    link = regex(r"\[[^\]]*\]\(([^)]+)\)")
    n_links = 0
    for md in md_files:
        base = md.parent
        for target in link.findall(md.read_text(encoding="utf-8")):
            target = target.split("#")[0].strip()
            if not target or target.startswith(("http://", "https://", "mailto:")):
                continue
            n_links += 1
            if not (base / target).resolve().exists():
                broken.append(f"{md.name}: {target}")
    check(not broken, "all relative documentation links resolve",
          f"{n_links} links" if not broken else f"broken {broken}")

    # --- hardware status (never claimed) ---
    print("[info] hardware: physical calculator NOT TESTED; CEmu NOT TESTED; "
          "TI-OS ROM test NOT TESTED (four autotest CRCs UNVERIFIED)")
    print(f"[info] package: {zip_path.name} — {len(zip_bytes)} bytes, sha256 {zip_digest}")

    if failures:
        print(f"\nrelease audit FAILED: {len(failures)} of {checks} checks failed")
        return 1
    print(f"\nrelease audit PASSED: {checks} checks")
    return 0


if __name__ == "__main__":
    sys.exit(main())
