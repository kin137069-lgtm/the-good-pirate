#!/usr/bin/env python3
"""Phase93 final packaging for The Good Pirate 0.91 (round25).

Replaces the stale phase92_build.sh shape (hardcoded 0.90 CI run,
0.90 assert/output, omitted shader_manifest.txt -> 14203 entries).

Bundle contract (exactly 14204 zip entries, game files 0):
  Payload/TheGoodPirateFull.app/TheGoodPirateFull        (CI objects
      linked minus AC4BootFnsStub, stripped, adhoc-signed claiming
      increased-memory-limit; sideloader re-signs, Gate B unchanged)
  Payload/TheGoodPirateFull.app/Info.plist               (expanded,
      no $(...), version 0.91/91)
  Payload/TheGoodPirateFull.app/pipeline_keys.bin        (6048 B)
  Payload/TheGoodPirateFull.app/pipeline_recipes_seed.bin
  Payload/TheGoodPirateFull.app/bink_pre/*.mp4           (4)
  Payload/TheGoodPirateFull.app/msl/*.msl                (14194,
      bytes/sha256 must match msl/shader_manifest.txt)
  Payload/TheGoodPirateFull.app/msl/shader_census.txt
  Payload/TheGoodPirateFull.app/msl/shader_manifest.txt  (NEW vs 0.90)

Derived data (MSL/keys/seed/bink_pre/liblifted) is LOCAL ONLY:
never commit, never upload, never run the real mode in public CI.
This script itself is generic paths/counts only, like package_ipa.sh.

Usage:
  tools/phase93_package.py --dry-run
      Validate every local input + manifest hash + entry arithmetic.
      No CI download, no link, no zip, NO IPA. Plist still 0.90 is
      reported as PENDING (version bump is final-step only).
  tools/phase93_package.py --ci-run <successful-run-id>
      Real build. Refuses before 2026-12-22T03:25:00Z (Hamza 6h
      order), refuses unless plist is 0.91/91, refuses on any
      count/hash/game-file mismatch. Output:
      build/boot/phase82_link/TheGoodPirateFull-0.91.ipa
"""
import argparse, hashlib, os, pathlib, shutil, subprocess, sys, zipfile
from datetime import datetime, timezone

ROOT = pathlib.Path(__file__).resolve().parent.parent
LINK = ROOT / "build/boot/phase82_link"
APP = "Payload/TheGoodPirateFull.app/"
VERSION, BUILD = "0.91", "91"
MSL_N, ENTRIES = 14194, 14204
GATE = datetime(2026, 12, 22, 3, 25, tzinfo=timezone.utc)
BINK = ["TWIMTBP.mp4", "abstergo_logo.mp4", "ac4bf_logo.mp4",
        "warning_disclaimer.mp4"]

def die(msg):
    print(f"phase93_package: ERROR: {msg}", file=sys.stderr); sys.exit(1)

def manifest():
    p = ROOT / "build/data/msl_all/shader_manifest.txt"
    if not p.is_file(): die(f"missing {p}")
    kv = dict(l.split("=", 1) for l in p.read_text().splitlines() if "=" in l)
    return p, kv

def check_inputs(dry):
    """Returns (msl_files, plist_text, problems, pending)."""
    problems, pending = [], []
    msl_dir = ROOT / "build/data/msl_all"
    msl = sorted(msl_dir.glob("*.msl"))
    if len(msl) != MSL_N: problems.append(f"msl count {len(msl)} != {MSL_N}")
    man_path, kv = manifest()
    h, total = hashlib.sha256(), 0
    for f in msl:  # same construction as tools/translate_all_msl.py
        data = f.read_bytes(); total += len(data)
        h.update(f.name.encode()); h.update(hashlib.sha256(data).digest())
    if kv.get("msl") != str(len(msl)):
        problems.append(f"manifest msl={kv.get('msl')} != {len(msl)}")
    if kv.get("bytes") != str(total):
        problems.append(f"manifest bytes={kv.get('bytes')} != {total}")
    if kv.get("sha256") != h.hexdigest():
        problems.append("manifest sha256 mismatch (MSL content changed?)")
    census = msl_dir / "shader_census.txt"
    if not census.is_file() or f"msl={MSL_N}" not in census.read_text():
        problems.append("shader_census.txt missing or msl count mismatch")
    keys = ROOT / "build/data/pipeline_keys.bin"
    if not keys.is_file() or keys.stat().st_size != 6048:
        problems.append("pipeline_keys.bin missing or != 6048 B")
    seed = ROOT / "build/data/pipeline_recipes_seed.bin"
    if not seed.is_file() or seed.stat().st_size == 0:
        problems.append("pipeline_recipes_seed.bin missing/empty")
    for name in BINK:
        if not (ROOT / "build/data/bink_pre" / name).is_file():
            problems.append(f"bink_pre/{name} missing")
    for extra in sorted((ROOT / "build/data/bink_pre").glob("*.mp4")):
        if extra.name not in BINK:
            problems.append(f"unexpected bink_pre/{extra.name}")
    plist = (ROOT / "src/ios/Info.plist").read_text()
    plist = plist.replace("$(PRODUCT_BUNDLE_IDENTIFIER)",
                          "local.hamza.thegoodpirate.full")
    plist = plist.replace("$(EXECUTABLE_NAME)", "TheGoodPirateFull")
    if "$(" in plist: problems.append("expanded plist still contains $(")
    if f"<string>{VERSION}</string>" not in plist or \
       f"<string>{BUILD}</string>" not in plist:
        (pending if dry else problems).append(
            f"plist not {VERSION}/{BUILD} yet (version bump = final step)")
    for tool in ("ld64.lld-23", "llvm-strip-23", "gh"):
        if not shutil.which(tool): problems.append(f"{tool} not on PATH")
    for p in (LINK / "adhoc_sign.py", LINK / "exported.txt",
              ROOT / "build/arm64-archive/liblifted-arm64.a",
              ROOT / "src/ios/TheGoodPirate.entitlements"):
        if not p.is_file(): problems.append(f"missing {p.relative_to(ROOT)}")
    if not list((LINK / "tbd").glob("*.tbd")):
        problems.append("no .tbd stubs in phase82_link/tbd")
    ent = ROOT / "src/ios/TheGoodPirate.entitlements"
    if ent.is_file() and "increased-memory-limit" not in ent.read_text():
        problems.append("entitlements do not claim increased-memory-limit")
    entries = 1 + 1 + 1 + 1 + len(BINK) + len(msl) + 1 + 1
    if entries != ENTRIES:
        problems.append(f"entry arithmetic {entries} != {ENTRIES}")
    print(f"msl={len(msl)} bytes={total} manifest_sha256={h.hexdigest()}")
    print(f"entries={entries} (exe1 plist1 keys1 seed1 bink{len(BINK)} "
          f"msl{len(msl)} census1 manifest1) game=0 target={ENTRIES}")
    print(f"seed_bytes={seed.stat().st_size if seed.is_file() else 0} "
          f"keys_bytes={keys.stat().st_size if keys.is_file() else 0}")
    return msl, plist, problems, pending

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--ci-run", help="successful CI run id (real mode)")
    a = ap.parse_args()
    if a.dry_run and a.ci_run: die("--dry-run and --ci-run are exclusive")
    if not a.dry_run and not a.ci_run:
        die("give --dry-run, or --ci-run <id> for the real build")
    if not a.dry_run and datetime.now(timezone.utc) < GATE:
        die(f"NO IPA before {GATE.isoformat()} (Hamza 6h order); "
            f"now {datetime.now(timezone.utc).isoformat()}")
    msl, plist, problems, pending = check_inputs(a.dry_run)
    for p in pending: print(f"PENDING: {p}")
    if problems:
        for p in problems: print(f"FAIL: {p}", file=sys.stderr)
        sys.exit(1)
    if a.dry_run:
        print("DRY-RUN PASS: inputs/manifest/entries proven; "
              "no CI download, no link, no zip, NO IPA built")
        return 0
    # ---- real mode (final step only, after the gate) ----
    dl = LINK / "ci_dl93"
    shutil.rmtree(dl, ignore_errors=True); dl.mkdir(parents=True)
    subprocess.run(["gh", "run", "download", a.ci_run, "-n",
                    "TheGoodPirate-ci-objects", "-D", str(dl)], check=True)
    objs = [str(p) for p in sorted(dl.glob("*.o"))
            if "AC4BootFnsStub" not in p.name]
    if not objs: die("no CI objects downloaded")
    print(f"ci_objects={len(objs)} (stub excluded)")
    unstripped, stripped = LINK / "TheGoodPirateFull93.unstripped", \
        LINK / "TheGoodPirateFull93.stripped"
    subprocess.run(["ld64.lld-23", "-arch", "arm64", "-platform_version",
                    "ios", "14.0", "14.0", "-pie", "-adhoc_codesign",
                    "-exported_symbols_list", str(LINK / "exported.txt"),
                    "-o", str(unstripped), *objs, "-all_load",
                    str(ROOT / "build/arm64-archive/liblifted-arm64.a"),
                    *[str(p) for p in sorted((LINK / "tbd").glob("*.tbd"))]],
                   check=True)
    shutil.copy(unstripped, stripped)
    subprocess.run(["llvm-strip-23", str(stripped)], check=True)
    subprocess.run([sys.executable, str(LINK / "adhoc_sign.py"),
                    str(stripped), "local.hamza.thegoodpirate.full",
                    str(ROOT / "src/ios/TheGoodPirate.entitlements")],
                   check=True)
    subprocess.run([sys.executable, str(LINK / "adhoc_sign.py"),
                    "--verify", str(stripped)], check=True)
    out = LINK / f"TheGoodPirateFull-{VERSION}.ipa"
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED,
                         compresslevel=6) as z:
        z.write(stripped, APP + "TheGoodPirateFull")
        z.writestr(APP + "Info.plist", plist)
        z.write(ROOT / "build/data/pipeline_keys.bin",
                APP + "pipeline_keys.bin")
        z.write(ROOT / "build/data/pipeline_recipes_seed.bin",
                APP + "pipeline_recipes_seed.bin")
        for name in BINK:
            z.write(ROOT / "build/data/bink_pre" / name,
                    APP + "bink_pre/" + name)
        for f in msl: z.write(f, APP + "msl/" + f.name)
        z.write(ROOT / "build/data/msl_all/shader_census.txt",
                APP + "msl/shader_census.txt")
        z.write(ROOT / "build/data/msl_all/shader_manifest.txt",
                APP + "msl/shader_manifest.txt")
    with zipfile.ZipFile(out) as z:
        names = z.namelist()
        game = sum(any(x in n for x in (".forge", ".pck", ".bk2"))
                   for n in names)
        pl = z.read(APP + "Info.plist").decode()
        assert len(names) == ENTRIES, len(names)
        assert sum(n.endswith(".msl") for n in names) == MSL_N
        assert game == 0 and "$(" not in pl and VERSION in pl
        assert APP + "msl/shader_manifest.txt" in names
    digest = hashlib.sha256(out.read_bytes()).hexdigest()
    print(f"IPA {out} bytes={out.stat().st_size} entries={ENTRIES} "
          f"msl={MSL_N} game=0 sha256={digest}")
    return 0

if __name__ == "__main__":
    sys.exit(main())
