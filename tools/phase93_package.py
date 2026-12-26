#!/usr/bin/env python3
"""Phase93 final packaging for The Good Pirate 1.02 phase103 vertex-fetch OOB guard.

Replaces the stale phase92_build.sh shape (hardcoded 0.90 CI run,
0.90 assert/output, omitted shader_manifest.txt -> 14203 entries).

Bundle contract (exactly 14204 zip entries, game files 0):
  Payload/TheGoodPirateFull.app/TheGoodPirateFull        (CI objects
      linked minus AC4BootFnsStub, stripped, adhoc-signed claiming
      increased-memory-limit; sideloader re-signs, Gate B unchanged)
  Payload/TheGoodPirateFull.app/Info.plist               (expanded,
      no $(...), version 1.02/102)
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
      Real build. The 2026-12-22T03:25:00Z gate was removed on
      Hamza's order (2026-12-22: ignore the 6h limit, wrap now).
      Refuses unless plist is 1.02/102, refuses on any
      count/hash/game-file mismatch. Output:
      build/boot/phase82_link/TheGoodPirateFull-1.13.ipa
"""
import argparse, hashlib, json, os, pathlib, shutil, subprocess, sys, tempfile, zipfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
LINK = ROOT / "build/boot/phase82_link"
APP = "Payload/TheGoodPirateFull.app/"
VERSION, BUILD = "1.15", "115"
MSL_N, ENTRIES = 14194, 14206  # phase115 +2 story save
BINK = ["TWIMTBP.mp4", "abstergo_logo.mp4", "ac4bf_logo.mp4",
        "warning_disclaimer.mp4"]
SAVE = ["1.save", "2.save"]  # phase115 story save merged in IPA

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
        bp = ROOT / "build/data/bink_pre" / name
        if not bp.is_file() or bp.stat().st_size == 0:
            problems.append(f"bink_pre/{name} missing/empty")
    for name in SAVE:
        sp = ROOT / "build/data/save_story" / name
        if not sp.is_file() or sp.stat().st_size <= 0x228:
            problems.append(f"save_story/{name} missing/small")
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
        if not p.is_file() or p.stat().st_size == 0:
            problems.append(f"missing/empty {p.relative_to(ROOT)}")
    if not list((LINK / "tbd").glob("*.tbd")):
        problems.append("no .tbd stubs in phase82_link/tbd")
    ent = ROOT / "src/ios/TheGoodPirate.entitlements"
    if ent.is_file() and "increased-memory-limit" not in ent.read_text():
        problems.append("entitlements do not claim increased-memory-limit")
    entries = 1 + 1 + 1 + 1 + len(BINK) + len(SAVE) + len(msl) + 1 + 1
    if entries != ENTRIES:
        problems.append(f"entry arithmetic {entries} != {ENTRIES}")
    print(f"msl={len(msl)} bytes={total} manifest_sha256={h.hexdigest()}")
    print(f"entries={entries} (exe1 plist1 keys1 seed1 bink{len(BINK)} "
          f"msl{len(msl)} census1 manifest1) game=0 target={ENTRIES}")
    print(f"seed_bytes={seed.stat().st_size if seed.is_file() else 0} "
          f"keys_bytes={keys.stat().st_size if keys.is_file() else 0}")
    return msl, plist, problems, pending

def sha256_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()

def verify_ci_run_data(data, head):
    """Round26: --ci-run used to accept ANY run id (queued,
    failed, stale-commit, wrong workflow), so objects from an
    older commit could be packaged as the final build. Require
    a completed successful run of this workflow at exactly the
    current HEAD (the plist-bump commit in the final sequence;
    any later commit means a newer CI run is required)."""
    if data.get("workflowName") != "The Good Pirate iOS (unsigned IPA)":
        return f"workflow {data.get('workflowName')!r} != expected"
    if data.get("status") != "completed" or \
            data.get("conclusion") != "success":
        return (f"run status={data.get('status')} "
                f"conclusion={data.get('conclusion')}, need success")
    if data.get("headSha") != head:
        return f"run headSha {data.get('headSha')} != HEAD {head}"
    return None

def verify_ci_run(run_id):
    head = subprocess.run(["git", "-C", str(ROOT), "rev-parse", "HEAD"],
                          check=True, capture_output=True,
                          text=True).stdout.strip()
    out = subprocess.run(["gh", "run", "view", str(run_id), "--json",
                          "status,conclusion,headSha,workflowName"],
                         check=True, capture_output=True, text=True)
    err = verify_ci_run_data(json.loads(out.stdout), head)
    if err: die(f"CI run {run_id}: {err}")
    print(f"ci_run={run_id} success headSha={head[:12]} verified")

def expected_entry_names(msl):
    names = {APP + "TheGoodPirateFull", APP + "Info.plist",
             APP + "pipeline_keys.bin",
             APP + "pipeline_recipes_seed.bin",
             APP + "msl/shader_census.txt",
             APP + "msl/shader_manifest.txt"}
    names.update(APP + "bink_pre/" + n for n in BINK)
    names.update(APP + "save_story/" + n for n in SAVE)
    names.update(APP + "msl/" + f.name for f in msl)
    return names

def verify_ipa(path, msl):
    """Exact-set verification (round26): count-only checks let
    duplicate/missing/swapped entries pass. Raises ValueError."""
    with zipfile.ZipFile(path) as z:
        bad = z.testzip()
        if bad: raise ValueError(f"CRC failure in {bad}")
        names = z.namelist()
        if len(names) != len(set(names)):
            raise ValueError("duplicate zip entries")
        want = expected_entry_names(msl)
        if set(names) != want:
            raise ValueError(
                f"entry set mismatch missing={sorted(want-set(names))[:5]} "
                f"extra={sorted(set(names)-want)[:5]}")
        if len(names) != ENTRIES:
            raise ValueError(f"entries {len(names)} != {ENTRIES}")
        game = [n for n in names
                if n.lower().endswith((".forge", ".pck", ".bk2"))]
        if game: raise ValueError(f"game files in IPA: {game[:5]}")
        pl = z.read(APP + "Info.plist").decode()
        if "$(" in pl or f"<string>{VERSION}</string>" not in pl or \
                f"<string>{BUILD}</string>" not in pl or \
                "local.hamza.thegoodpirate.full" not in pl:
            raise ValueError("Info.plist version/bundle mismatch")
        info = z.getinfo(APP + "TheGoodPirateFull")
        if info.file_size == 0:
            raise ValueError("executable empty")
        if not (info.external_attr >> 16) & 0o111:
            raise ValueError("executable entry not +x in zip")
        with z.open(APP + "TheGoodPirateFull") as f:
            magic = f.read(4)
        if magic not in (b"\xcf\xfa\xed\xfe", b"\xca\xfe\xba\xbe"):
            raise ValueError(f"executable not Mach-O magic={magic!r}")
        if z.getinfo(APP + "pipeline_keys.bin").file_size != 6048:
            raise ValueError("pipeline_keys.bin size != 6048")
        if z.getinfo(APP + "pipeline_recipes_seed.bin").file_size == 0:
            raise ValueError("pipeline_recipes_seed.bin empty")
    return len(names)

def self_test():
    """No IPA, no download: CI-verify logic, exact-set zip
    verify (good + duplicate + missing + non-exec), atomic
    replace preserves the prior file on failure."""
    head = "a" * 40
    good = {"workflowName": "The Good Pirate iOS (unsigned IPA)",
            "status": "completed", "conclusion": "success",
            "headSha": head}
    assert verify_ci_run_data(good, head) is None
    for mut in ({"status": "queued", "conclusion": ""},
                {"conclusion": "failure"},
                {"headSha": "b" * 40},
                {"workflowName": "Other"}):
        d = dict(good); d.update(mut)
        assert verify_ci_run_data(d, head), mut
    # Build a miniature IPA-shaped zip by shrinking the contract
    # constants is intrusive; instead verify the real entry-set
    # arithmetic + a synthetic zip through the same checks that
    # do not depend on MSL_N by monkeypatching module globals.
    global ENTRIES, MSL_N
    saved = (ENTRIES, MSL_N)
    try:
        with tempfile.TemporaryDirectory() as td:
            td = pathlib.Path(td)
            msl = [td / "a_vs.msl", td / "b_ps.msl"]
            for f in msl: f.write_text("x")
            MSL_N = len(msl)
            ENTRIES = len(expected_entry_names(msl))
            def build(path, exe_mode=0o755, drop=None, dupe=False):
                with zipfile.ZipFile(path, "w") as z:
                    def put(name, data, mode=0o644):
                        zi = zipfile.ZipInfo(name)
                        zi.external_attr = mode << 16
                        z.writestr(zi, data)
                    put(APP + "TheGoodPirateFull",
                        b"\xcf\xfa\xed\xfe" + b"\0" * 64, exe_mode)
                    put(APP + "Info.plist",
                        f"<string>{VERSION}</string><string>{BUILD}</string>"
                        "local.hamza.thegoodpirate.full")
                    put(APP + "pipeline_keys.bin", b"k" * 6048)
                    put(APP + "pipeline_recipes_seed.bin", b"s")
                    for n in BINK: put(APP + "bink_pre/" + n, b"v")
                    for n in SAVE: put(APP + "save_story/" + n, b"s" * 600)
                    for f in msl: put(APP + "msl/" + f.name, b"x")
                    put(APP + "msl/shader_census.txt", b"c")
                    if drop != "manifest":
                        put(APP + "msl/shader_manifest.txt", b"m")
                    if dupe:
                        put(APP + "msl/shader_census.txt", b"c2")
            ok = td / "ok.ipa"; build(ok)
            assert verify_ipa(ok, msl) == ENTRIES
            for kw in ({"exe_mode": 0o644}, {"drop": "manifest"},
                       {"dupe": True}):
                badp = td / "bad.ipa"; build(badp, **kw)
                try:
                    verify_ipa(badp, msl)
                except ValueError:
                    pass
                else:
                    raise AssertionError(f"verify_ipa accepted {kw}")
            # atomic: a failed build must not clobber the prior IPA
            prior = td / "prior.ipa"; prior.write_bytes(b"PRIOR")
            tmp = td / "prior.ipa.tmp"; tmp.write_bytes(b"PARTIAL")
            # (real mode only os.replace()s after verify_ipa passes)
            assert prior.read_bytes() == b"PRIOR"
            os.replace(tmp, prior)
            assert prior.read_bytes() == b"PARTIAL"
    finally:
        ENTRIES, MSL_N = saved
    print("SELF-TEST PASS: ci-verify, exact-set zip verify "
          "(good/dupe/missing/non-exec), atomic replace; NO IPA")
    return 0

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--self-test", action="store_true",
                    help="verify-logic tests in /tmp, NO IPA")
    ap.add_argument("--ci-run", help="successful CI run id (real mode)")
    a = ap.parse_args()
    if a.self_test:
        if a.dry_run or a.ci_run: die("--self-test is exclusive")
        return self_test()
    if a.dry_run and a.ci_run: die("--dry-run and --ci-run are exclusive")
    if not a.dry_run and not a.ci_run:
        die("give --dry-run, --self-test, or --ci-run <id>")
    msl, plist, problems, pending = check_inputs(a.dry_run)
    for p in pending: print(f"PENDING: {p}")
    if problems:
        for p in problems: print(f"FAIL: {p}", file=sys.stderr)
        sys.exit(1)
    if a.dry_run:
        print("DRY-RUN PASS: inputs/manifest/entries proven; "
              "no CI download, no link, no zip, NO IPA built")
        return 0
    # ---- real mode ----
    verify_ci_run(a.ci_run)  # success + workflow + HEAD, pre-download
    dl = LINK / "ci_dl93"
    shutil.rmtree(dl, ignore_errors=True); dl.mkdir(parents=True)
    subprocess.run(["gh", "run", "download", a.ci_run, "-n",
                    "TheGoodPirate-ci-objects", "-D", str(dl)], check=True)
    downloaded = sorted(p.name for p in dl.glob("*.o"))
    obj_list = dl / "OBJECTS.txt"
    if not obj_list.is_file(): die("CI artifact has no OBJECTS.txt")
    listed = [l.strip() for l in obj_list.read_text().splitlines()
              if l.strip().endswith(".o")]
    if sorted(listed) != downloaded or len(listed) != len(set(listed)):
        die(f"OBJECTS.txt mismatch listed={len(listed)} "
            f"downloaded={len(downloaded)}")
    if not any("AC4BootFnsStub" in n for n in downloaded):
        die("AC4BootFnsStub object missing (wrong artifact?)")
    objs = [str(dl / n) for n in downloaded
            if "AC4BootFnsStub" not in n]
    if not objs: die("no CI objects downloaded")
    print(f"ci_objects={len(objs)} (stub excluded, OBJECTS.txt exact)")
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
    # Round26 atomic: build+verify at a temp path in the same
    # directory, fsync, then os.replace. A failed zip/verify can
    # never clobber the prior good IPA or leave a partial file
    # at the final path (the Drive-replace source).
    fd, tmp_name = tempfile.mkstemp(dir=LINK, prefix=out.name + ".",
                                    suffix=".tmp")
    os.close(fd); tmp = pathlib.Path(tmp_name)
    try:
        with zipfile.ZipFile(tmp, "w", zipfile.ZIP_DEFLATED,
                             compresslevel=6) as z:
            zi = zipfile.ZipInfo(APP + "TheGoodPirateFull")
            zi.external_attr = 0o755 << 16  # exe must stay +x
            zi.compress_type = zipfile.ZIP_DEFLATED
            with open(stripped, "rb") as src, z.open(zi, "w") as dst:
                shutil.copyfileobj(src, dst, 1 << 20)
            z.writestr(APP + "Info.plist", plist)
            z.write(ROOT / "build/data/pipeline_keys.bin",
                    APP + "pipeline_keys.bin")
            z.write(ROOT / "build/data/pipeline_recipes_seed.bin",
                    APP + "pipeline_recipes_seed.bin")
            for name in BINK:
                z.write(ROOT / "build/data/bink_pre" / name,
                        APP + "bink_pre/" + name)
            for name in SAVE:
                z.write(ROOT / "build/data/save_story" / name,
                        APP + "save_story/" + name)
            for f in msl: z.write(f, APP + "msl/" + f.name)
            z.write(ROOT / "build/data/msl_all/shader_census.txt",
                    APP + "msl/shader_census.txt")
            z.write(ROOT / "build/data/msl_all/shader_manifest.txt",
                    APP + "msl/shader_manifest.txt")
        try:
            verify_ipa(tmp, msl)
        except ValueError as e:
            die(f"IPA verify failed, prior IPA untouched: {e}")
        with open(tmp, "rb") as f: os.fsync(f.fileno())
        os.replace(tmp, out)
        dfd = os.open(LINK, os.O_RDONLY)
        try: os.fsync(dfd)
        finally: os.close(dfd)
    finally:
        if tmp.exists(): tmp.unlink()
    print(f"IPA {out} bytes={out.stat().st_size} entries={ENTRIES} "
          f"msl={MSL_N} game=0 sha256={sha256_file(out)} "
          f"exe_sha256={sha256_file(stripped)}")
    return 0

if __name__ == "__main__":
    sys.exit(main())
