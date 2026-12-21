#!/usr/bin/env python3
"""Translate ALL extracted DXBC (build/shaders_all) to bundled MSL.

Parallel (4 workers), structure-checked with verify_msl's checker.
Output build/data/msl_all/<fnv>_<stage>.msl + shader_census.txt copy
+ translate_report.json. GS/HS/DS counted skipped (no Metal equiv).
Derived MSL stays local / inside the Drive IPA only.
"""
import collections, hashlib, json, multiprocessing as mp, os, re, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
sys.path.insert(0, os.path.join(ROOT, "src/metal"))
import dxbc2msl  # noqa: E402
import verify_msl  # noqa: E402
SRC = os.path.join(ROOT, "build/shaders_all")
DST = os.path.join(ROOT, "build/data/msl_all")

def one(name):
    m = re.match(r"^([0-9a-f]+)_([a-z]+)_(\d+)\.dxbc$", name)
    if not m:
        return dict(dxbc=name, status="badname")
    fnv, stage = m.group(1), m.group(2)
    if stage not in ("vs", "ps", "cs"):
        return dict(dxbc=name, fnv=fnv, stage=stage, status="skipped_stage")
    try:
        sh, tr, msl = dxbc2msl.translate_file(os.path.join(SRC, name))
    except Exception as e:
        return dict(dxbc=name, fnv=fnv, stage=stage, status="translate_error",
                    error=repr(e))
    rec = dict(dxbc=name, fnv=fnv, stage=stage,
               fully_translated=bool(tr.fully_translated),
               unsupported=tr.unsupported_total,
               unsupported_kinds=dict(tr.unsupported),
               caveats=sum(tr.caveats.values()),
               decode_errors=len(sh.decode_errors))
    errors = verify_msl.structure_check(rec, msl, tr)
    rec["structure_errors"] = errors
    rec["status"] = "pass" if not errors else "structure_fail"
    rec["msl_bytes"] = len(msl.encode())
    # magenta placeholder text must never ship in generated MSL
    if "float4(1.0,0.0,1.0" in msl or "float4(1,0,1" in msl:
        rec["status"] = "structure_fail"
        rec["structure_errors"] = errors + ["magenta constant in MSL"]
    with open(os.path.join(DST, "%s_%s.msl" % (fnv, stage)), "w") as f:
        f.write(msl)
    return rec

def main():
    os.makedirs(DST, exist_ok=True)
    files = sorted(f for f in os.listdir(SRC) if f.endswith(".dxbc"))
    print("dxbc", len(files), flush=True)
    with mp.Pool(4) as pool:
        records = []
        for i, rec in enumerate(pool.imap_unordered(one, files, 64)):
            records.append(rec)
            if (i + 1) % 2000 == 0:
                print("done", i + 1, flush=True)
    by = collections.Counter(r["status"] for r in records)
    by_stage = collections.Counter()
    for r in records:
        by_stage[(r.get("stage", "?"), r["status"])] += 1
    unsup = collections.Counter()
    for r in records:
        for k, v in r.get("unsupported_kinds", {}).items():
            unsup[k] += v
    summary = dict(total=len(records), by_status=dict(by),
                   by_stage_status={"%s/%s" % k: v for k, v in
                                    sorted(by_stage.items())},
                   unsupported_kinds=dict(unsup),
                   msl_bytes=sum(r.get("msl_bytes", 0) for r in records),
                   failures=[r for r in records
                             if r["status"] not in ("pass", "skipped_stage")][:200])
    # Round10: content manifest bundled beside the MSL so the app
    # can invalidate the pipeline archive/markers when MSL content
    # changes (count+bytes alone misses same-size changes). Derived
    # local only, like the MSL itself; never pushed.
    msl_files = sorted(f for f in os.listdir(DST) if f.endswith(".msl"))
    h = hashlib.sha256(); total = 0
    for f in msl_files:
        data = open(os.path.join(DST, f), "rb").read(); total += len(data)
        h.update(f.encode()); h.update(hashlib.sha256(data).digest())
    with open(os.path.join(DST, "shader_manifest.txt"), "w") as f:
        f.write("msl=%d\nbytes=%d\nsha256=%s\ntranslator=phase93-round10\n"
                % (len(msl_files), total, h.hexdigest()))
    with open(os.path.join(ROOT, "build/data/translate_report.json"), "w") as f:
        json.dump(summary, f, indent=1)
    print(json.dumps({k: v for k, v in summary.items() if k != "failures"},
                     indent=1))
    for r in summary["failures"][:30]:
        print("FAIL", r["dxbc"], r["status"], r.get("structure_errors"),
              r.get("error", ""))

if __name__ == "__main__":
    main()
