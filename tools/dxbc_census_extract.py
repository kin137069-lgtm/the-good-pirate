#!/usr/bin/env python3
"""Extract/census ALL DXBC shaders from forge/data (phase81).

Decodes every forge package entry (phase32/33 LZO/Adler formula via
astc_enumerate.decode_entry), scans decoded streams + raw non-forge
data files (exe/dll/etc) + captured build/shaders for valid DXBC
containers (magic, total size, chunk table, SHEX/SHDR, parseable
stage), dedupes by SHA-256, writes unique DXBC to build/shaders_all/
(local derived data, never publish) and a census manifest to
build/data/shader_census.{json,txt}. Multiplayer-only shaders are
counted and excluded from the bundle set (MP out of scope); SP DLC
included. FNV-1a-32 naming matches the runtime shader key.
"""
import collections, glob, hashlib, json, mmap, os, struct, sys, time
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GD = os.path.join(ROOT, "game/Assassin's Creed IV Black Flag")
sys.path.insert(0, os.path.join(ROOT, "tools"))
sys.path.insert(0, os.path.join(ROOT, "src/metal"))
from forge_texture_census import parse_forge  # noqa: E402
from astc_enumerate import decode_entry  # noqa: E402
import dxbc2msl  # noqa: E402

def fnv32(b):
    h = 2166136261
    for x in b:
        h = ((h ^ x) * 16777619) & 0xFFFFFFFF
    return "%08x" % h

def scan(buf, src, cat, occ, uniq):
    i = buf.find(b"DXBC")
    while i >= 0:
        occ["magic"] += 1
        ok = False
        if i + 32 <= len(buf):
            total, nch = struct.unpack_from("<II", buf, i + 24)
            if 32 <= total <= (16 << 20) and i + total <= len(buf) \
                    and 0 < nch < 64 and 32 + 4 * nch <= total:
                offs = struct.unpack_from("<%dI" % nch, buf, i + 32)
                if all(32 <= o < total - 8 for o in offs):
                    blob = bytes(buf[i:i + total])
                    chunks = [blob[o:o + 4] for o in offs]
                    if b"SHEX" in chunks or b"SHDR" in chunks:
                        try:
                            stage = dxbc2msl.parse_dxbc(blob, "x.dxbc").stage
                        except Exception:
                            stage = None
                        if stage:
                            ok = True
                            occ["valid"] += 1
                            occ["stage_" + stage] += 1
                            key = hashlib.sha256(blob).hexdigest()
                            rec = uniq.get(key)
                            if rec is None:
                                rec = uniq[key] = dict(
                                    sha256=key, fnv=fnv32(blob), stage=stage,
                                    size=total, cats=set(), srcs=[],
                                    blob=blob)
                            rec["cats"].add(cat)
                            if len(rec["srcs"]) < 3:
                                rec["srcs"].append(src + "@" + str(i))
                            i = buf.find(b"DXBC", i + total)
                            continue
        if not ok:
            occ["invalid"] += 1
            i = buf.find(b"DXBC", i + 4)

def main():
    t0 = time.time()
    uniq = {}
    occ = collections.Counter()
    # captured runtime shaders
    cap = 0
    for p in sorted(glob.glob(os.path.join(ROOT, "build/shaders/*.dxbc"))):
        scan(open(p, "rb").read(), "captured/" + os.path.basename(p),
             "captured", occ, uniq)
        cap += 1
    print("captured files", cap, "uniq", len(uniq), flush=True)
    # decoded forge entries, all forges
    forges = sorted(glob.glob(os.path.join(GD, "**/*.forge"), recursive=True))
    ent = dec = fail = 0
    failk = collections.Counter()
    for p in forges:
        rel = os.path.relpath(p, GD)
        top = rel.split(os.sep)[0]
        cat = "multi" if top == "multi" else \
            "dlc" if top.startswith("dlc_") else "base"
        info = parse_forge(p, rel, False)
        with open(p, "rb") as fh:
            mm = mmap.mmap(fh.fileno(), 0, access=mmap.ACCESS_READ)
            for off, _iid, z in info["_entries"]:
                if not z:
                    continue
                ent += 1
                try:
                    logical, _tab, _cnt, _t2 = decode_entry(
                        bytes(mm[off:off + z]))
                    dec += 1
                except Exception as e:
                    fail += 1
                    failk[str(e)] += 1
                    continue
                scan(logical, rel + ":entry%d" % off, cat, occ, uniq)
            mm.close()
        print("forge", rel, "uniq", len(uniq), "valid", occ["valid"],
              "sec", round(time.time() - t0, 1), flush=True)
    # raw non-forge data files (exe/dll/map/lang/...; skip video/audio)
    raw_files = 0
    for p in sorted(glob.glob(os.path.join(GD, "**/*"), recursive=True)):
        if not os.path.isfile(p):
            continue
        if os.path.splitext(p)[1].lower() in (
                ".forge", ".pck", ".bk2", ".bik", ".jpg", ".png"):
            continue
        rel = os.path.relpath(p, GD)
        top = rel.split(os.sep)[0]
        cat = "multi" if top == "multi" else \
            "dlc" if top.startswith("dlc_") else "data"
        raw_files += 1
        with open(p, "rb") as fh:
            try:
                mm = mmap.mmap(fh.fileno(), 0, access=mmap.ACCESS_READ)
            except ValueError:
                continue
            scan(mm, rel, cat, occ, uniq)
            mm.close()
    print("raw non-forge files", raw_files, "uniq", len(uniq), flush=True)

    bundle = [r for r in uniq.values()
              if r["cats"] - {"multi"}]
    multi_only = [r for r in uniq.values() if r["cats"] == {"multi"}]
    by_stage = collections.Counter(r["stage"] for r in bundle)
    by_cat = collections.Counter()
    for r in bundle:
        for c in r["cats"]:
            by_cat[c] += 1
    # fnv collisions inside bundle set (runtime key is fnv+stage)
    fnv_seen = {}
    collisions = []
    for r in sorted(bundle, key=lambda r: (r["fnv"], r["stage"], r["sha256"])):
        k = (r["fnv"], r["stage"])
        if k in fnv_seen and fnv_seen[k] != r["sha256"]:
            collisions.append([k[0], k[1], fnv_seen[k], r["sha256"]])
        fnv_seen.setdefault(k, r["sha256"])
    outdir = os.path.join(ROOT, "build/shaders_all")
    os.makedirs(outdir, exist_ok=True)
    written = 0
    for r in bundle:
        name = "%s_%s_%d.dxbc" % (r["fnv"], r["stage"], r["size"])
        path = os.path.join(outdir, name)
        if os.path.exists(path) and \
                hashlib.sha256(open(path, "rb").read()).hexdigest() != r["sha256"]:
            name = "%s_%s_%d_%s.dxbc" % (r["fnv"], r["stage"], r["size"],
                                         r["sha256"][:8])
            path = os.path.join(outdir, name)
        if not os.path.exists(path):
            open(path, "wb").write(r["blob"])
            written += 1
        r["file"] = name
    manifest = dict(
        forges=len(forges), entries=ent, decoded=dec, decode_fail=fail,
        decode_fail_kinds=dict(failk), occurrences=dict(occ),
        unique_all=len(uniq), unique_bundle=len(bundle),
        multi_only=len(multi_only), by_stage=dict(by_stage),
        by_category=dict(by_cat), fnv_collisions=collisions,
        captured_files=cap,
        new_vs_captured=sum(1 for r in bundle
                            if "captured" not in r["cats"]),
        shaders=[dict(sha256=r["sha256"], fnv=r["fnv"], stage=r["stage"],
                      size=r["size"], cats=sorted(r["cats"]),
                      srcs=r["srcs"], file=r.get("file"))
                 for r in sorted(bundle, key=lambda r: r["file"])],
        multi_only_shaders=[dict(sha256=r["sha256"], fnv=r["fnv"],
                                 stage=r["stage"], size=r["size"])
                            for r in multi_only],
        seconds=round(time.time() - t0, 1))
    os.makedirs(os.path.join(ROOT, "build/data"), exist_ok=True)
    with open(os.path.join(ROOT, "build/data/shader_census.json"), "w") as f:
        json.dump(manifest, f, indent=1)
    translatable = sum(by_stage[s] for s in ("vs", "ps", "cs"))
    with open(os.path.join(ROOT, "build/data/shader_census.txt"), "w") as f:
        f.write("msl=%d\nvs=%d\nps=%d\ncs=%d\ngs=%d\nhs=%d\nds=%d\n"
                "unique_bundle=%d\nunique_all=%d\nmulti_only=%d\n"
                % (translatable, by_stage["vs"], by_stage["ps"],
                   by_stage["cs"], by_stage["gs"], by_stage["hs"],
                   by_stage["ds"], len(bundle), len(uniq), len(multi_only)))
    print(json.dumps({k: v for k, v in manifest.items()
                      if k not in ("shaders", "multi_only_shaders")},
                     indent=1))
    print("written", written, "to", outdir)

if __name__ == "__main__":
    main()
