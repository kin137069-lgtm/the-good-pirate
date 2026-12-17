#!/usr/bin/env python3
"""AC4 ASTC phase35 track C: encoder check, BC-decode validation,
enum3 alpha census (sampled), raw-format census + channel stats.

Local/read-only on game data. No transcode is attempted when no ASTC
encoder is present (checked at runtime); no quality claim is made.
Extraction reuses the proven phase33/34 path: primary location from
build/data/astc_stageb_enumeration.json, entry decoded by
astc_enumerate.decode_entry (chunk-table formula + Adler32 + LZO1X),
chain verified by sha256 + project FNV before any inspection.

Usage: astc_phase35.py [--out build/data/astc_phase35.json]
"""
import argparse, collections, hashlib, json, mmap, shutil, struct
import sys, time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GD = ROOT / "game/Assassin's Creed IV Black Flag"
sys.path.insert(0, str(ROOT / "tools"))
from astc_enumerate import decode_entry, mip_sizes, astc_bytes  # noqa: E402
from astc_sidecar import decode_bc_mip0, fnv  # noqa: E402

ENUM = json.load(open(ROOT / "build/data/astc_stageb_enumeration.json"))
ENTRIES = ENUM["entries"]

_mm = {}
_entry_cache = {}

def extract(rec):
    """Decode primary entry, return verified tight chain bytes."""
    p = rec["primary"]
    key = (p["forge"], p["entry_off"])
    if key not in _entry_cache:
        if p["forge"] not in _mm:
            f = open(GD / p["forge"], "rb")
            _mm[p["forge"]] = mmap.mmap(f.fileno(), 0,
                                        access=mmap.ACCESS_READ)
        m = _mm[p["forge"]]
        entry = bytes(m[p["entry_off"]:p["entry_off"] + p["entry_size"]])
        logical, tab, _n, tab2 = decode_entry(entry)
        assert tab == p["chunk_table_off"] and tab2 == p["chunk_table2_off"], \
            (rec["name"], tab, p)
        _entry_cache[key] = logical
    logical = _entry_cache[key]
    chain = logical[p["dec_mip0_off"]:p["dec_mip0_off"] + rec["chain_bytes"]]
    assert len(chain) == rec["chain_bytes"]
    assert hashlib.sha256(chain).hexdigest() == rec["sha256"], rec["name"]
    assert f"{fnv(chain):016x}" == rec["fnv"], rec["name"]
    return chain

def pick(sel, n=1, max_entry=4_000_000, median=False):
    """Deterministic by primary entry size, name tiebreak.
    Default smallest (cheap decode; alpha census). median=True for
    representative samples: smallest-entry picks hit constant
    placeholder chains (phase35 first run), median avoids them."""
    sel = [r for r in sel if r["primary"]["entry_size"] <= max_entry]
    sel.sort(key=lambda r: (r["primary"]["entry_size"], r["name"],
                            r["sha256"]))
    if median and sel:
        mid = len(sel) // 2
        return sel[mid:mid + n]
    return sel[:n]

# ---- 1. encoder availability ----
def encoder_check():
    names = ["astcenc", "astcenc-sse2", "astcenc-sse4.1", "astcenc-avx2",
             "astcenc-neon", "compressonatorcli", "CompressonatorCLI",
             "toktx", "basisu", "nvcompress", "texconv", "crunch",
             "PVRTexToolCLI", "etcpack", "etc2comp"]
    found = {n: shutil.which(n) for n in names}
    import importlib.util
    libs = {m: bool(importlib.util.find_spec(m)) for m in
            ["PIL", "numpy", "cv2", "astc_encoder", "texture2ddecoder",
             "imagecodecs"]}
    return dict(binaries=found, python_libs=libs,
                any_encoder=any(found.values()))

# ---- 2. BC decoder validation on synthetic blocks (exact expected) ----
def bc_synthetic():
    checks = []
    # BC1 opaque 4-color: c0=white(0xffff) c1=black, indices 0,1,2,3,...
    idx = sum((i % 4) << (2 * i) for i in range(16))
    blk = struct.pack("<HHI", 0xFFFF, 0x0000, idx)
    px = decode_bc_mip0(blk, 4, 4, 71)
    exp = [(255, 255, 255, 255), (0, 0, 0, 255),
           (170, 170, 170, 255), (85, 85, 85, 255)]
    checks.append(("bc1_4color", px[:4] == exp, px[:4]))
    # BC1 punch-through: c0<c1, index3 = transparent, index2 = midpoint
    blk = struct.pack("<HHI", 0x0000, 0xFFFF, idx)
    px = decode_bc_mip0(blk, 4, 4, 71)
    exp = [(0, 0, 0, 255), (255, 255, 255, 255),
           (127, 127, 127, 255), (0, 0, 0, 0)]
    checks.append(("bc1_punchthrough", px[:4] == exp, px[:4]))
    # BC2 explicit alpha nibbles 0..15 -> *17; color forced 4-color
    alpha = bytes([(2 * i) | ((2 * i + 1) << 4) for i in range(8)])
    blk = alpha + struct.pack("<HHI", 0x0000, 0xFFFF, 0)
    px = decode_bc_mip0(blk, 4, 4, 74)
    checks.append(("bc2_alpha", [p[3] for p in px] ==
                   [i * 17 for i in range(16)], [p[3] for p in px]))
    # BC3 alpha ramp a0=255 a1=0 (a0>a1): 255,0,218,182,145,109,72,36
    bits = sum((i % 8) << (3 * i) for i in range(16))
    blk = bytes([255, 0]) + bits.to_bytes(6, "little") + \
        struct.pack("<HHI", 0xFFFF, 0x0000, 0)
    px = decode_bc_mip0(blk, 4, 4, 77)
    exp = [255, 0, 218, 182, 145, 109, 72, 36]
    checks.append(("bc3_alpha_ramp", [p[3] for p in px[:8]] == exp,
                   [p[3] for p in px[:8]]))
    # BC3 alpha a0<a1 ramp ends 0,255
    blk = bytes([0, 255]) + bits.to_bytes(6, "little") + \
        struct.pack("<HHI", 0xFFFF, 0x0000, 0)
    px = decode_bc_mip0(blk, 4, 4, 77)
    exp = [0, 255, 51, 102, 153, 204, 0, 255]
    checks.append(("bc3_alpha_ramp_lo", [p[3] for p in px[:8]] == exp,
                   [p[3] for p in px[:8]]))
    for name, ok, got in checks:
        assert ok, (name, got)
    return [c[0] for c in checks]

# ---- 3. sample chains: decode + size math ----
def bc1_block_stats(data):
    """BC1-format block census over tight mip bytes."""
    nb = len(data) // 8
    le = idx3_le = idx3_all = 0
    for i in range(nb):
        c0, c1, idx = struct.unpack_from("<HHI", data, i * 8)
        n3 = sum(1 for j in range(16) if (idx >> (2 * j)) & 3 == 3)
        idx3_all += n3
        if c0 <= c1:
            le += 1
            idx3_le += n3
    return dict(blocks=nb, c0_le_c1=le, idx3_in_le_blocks=idx3_le,
                idx3_all=idx3_all)

def sample_chains():
    E = ENTRIES
    want = [
        ("BC1 normal 1024", [r for r in E if r["enum"] == 2 and
         "normal" in r["name"].lower() and r["w"] == 1024]),
        ("BC1 diffuse 512", [r for r in E if r["enum"] == 2 and
         "diffuse" in r["name"].lower() and r["w"] == 512]),
        ("BC1 small mips1", [r for r in E if r["enum"] == 2 and
         r["mips"] == 1 and r["w"] <= 256]),
        ("BC2", [r for r in E if r["enum"] == 4]),
        ("BC3 UI small", [r for r in E if r["enum"] == 5 and
         r["mips"] == 1 and r["w"] <= 256]),
        ("BC3 large mips", [r for r in E if r["enum"] == 5 and
         r["w"] == 1024 and r["mips"] > 1]),
        ("enum3 tile 256 mips1", [r for r in E if r["enum"] == 3 and
         r["w"] == 256 and r["mips"] == 1]),
        ("enum3 diffuse mips", [r for r in E if r["enum"] == 3 and
         "diffuse" in r["name"].lower() and r["mips"] > 1]),
    ]
    fmt_dxgi = {2: 71, 3: 71, 4: 74, 5: 77}
    out = []
    for label, sel in want:
        for rec in pick(sel, 1, max_entry=8_000_000, median=True):
            t0 = time.time()
            chain = extract(rec)
            ms = mip_sizes(rec["w"], rec["h"], rec["mips"], rec["enum"])
            assert sum(ms) * rec["slices"] == rec["chain_bytes"]
            mip0 = chain[:ms[0]]
            td = time.time()
            px = decode_bc_mip0(mip0, rec["w"], rec["h"],
                                fmt_dxgi[rec["enum"]])
            dec_ms = (time.time() - td) * 1000
            n = len(px)
            mean = [round(sum(p[i] for p in px) / n, 1) for i in range(4)]
            out.append(dict(
                label=label, name=rec["name"], enum=rec["enum"],
                w=rec["w"], h=rec["h"], mips=rec["mips"],
                slices=rec["slices"], chain_bytes=rec["chain_bytes"],
                astc={f"{b}x{b}": astc_bytes(rec["w"], rec["h"],
                      rec["mips"], rec["slices"], b)
                      for b in (4, 5, 6, 8)},
                mip0_mean_rgba=mean,
                mip0_alpha0=sum(1 for p in px if p[3] == 0),
                mip0_alpha_lt255=sum(1 for p in px if p[3] < 255),
                mip0_distinct_rgb=len(set(p[:3] for p in px)),
                bc1_blocks=(bc1_block_stats(mip0)
                            if rec["enum"] in (2, 3) else None),
                decode_mip0_ms=round(dec_ms, 1),
                extract_s=round(time.time() - t0, 3)))
    return out

# ---- 4. enum3 vs enum2 alpha census (stratified sample) ----
def alpha_census(enum, per_stratum=15):
    sel = [r for r in ENTRIES if r["enum"] == enum]
    strata = collections.defaultdict(list)
    for r in sel:
        key = (r["w"], r["h"], 1 if r["mips"] == 1 else 2)
        strata[key].append(r)
    # largest strata by unique bytes first; sample within each
    order = sorted(strata, key=lambda k: -sum(r["chain_bytes"]
                                              for r in strata[k]))
    tot = collections.Counter()
    sampled = []
    for key in order[:8]:
        for rec in pick(strata[key], per_stratum):
            chain = extract(rec)
            ms = mip_sizes(rec["w"], rec["h"], rec["mips"], enum)
            st = bc1_block_stats(chain[:ms[0]])  # mip0 only, disclosed
            tot.update(st)
            tot["chains"] += 1
            tot["mip0_bytes"] += ms[0]
            if st["idx3_in_le_blocks"]:
                tot["chains_with_transparent"] += 1
            sampled.append(rec["name"])
    px = tot["blocks"] * 16
    return dict(enum=enum, sampled_chains=tot["chains"],
                mip0_bytes=tot["mip0_bytes"], blocks=tot["blocks"],
                c0_le_c1_blocks=tot["c0_le_c1"],
                c0_le_c1_frac=round(tot["c0_le_c1"] / tot["blocks"], 4),
                transparent_px=tot["idx3_in_le_blocks"],
                transparent_frac=round(tot["idx3_in_le_blocks"] / px, 6),
                chains_with_transparent=tot["chains_with_transparent"],
                strata=[[list(k), len(strata[k])] for k in order[:8]])

# ---- 5. raw census + channel stats ----
def raw_census():
    out = {}
    for enum in (0, 7, 8, 9):
        sel = [r for r in ENTRIES if r["enum"] == enum]
        out[str(enum)] = dict(
            unique=len(sel), chain_bytes=sum(r["chain_bytes"] for r in sel),
            locations=sum(r["locations"] for r in sel),
            loc_bytes=None,  # per-location bytes not in unique index
            mips1=sum(1 for r in sel if r["mips"] == 1),
            slices6=sum(1 for r in sel if r["slices"] == 6),
            astc={f"{b}x{b}": sum(astc_bytes(r["w"], r["h"], r["mips"],
                  r["slices"], b) for r in sel) for b in (4, 5, 6, 8)},
            top_dims=[list(k) + [v] for k, v in collections.Counter(
                (r["w"], r["h"], r["mips"]) for r in sel).most_common(5)])
    # enum0 name classes (name is evidence, not proven class field)
    e0 = [r for r in ENTRIES if r["enum"] == 0]
    classes = {}
    for label, pred in [
            ("Irr-*", lambda n: n.lower().startswith("irr")),
            ("mask", lambda n: "mask" in n.lower()),
            ("wave/ocean", lambda n: "wave" in n.lower() or
             "ocean" in n.lower()),
            ("worldlightmap", lambda n: "worldlightmap" in n.lower()),
            ("normal", lambda n: "normal" in n.lower()),
            ("ui", lambda n: "ui" in n.lower())]:
        sel = [r for r in e0 if pred(r["name"])]
        classes[label] = dict(unique=len(sel),
                              chain_bytes=sum(r["chain_bytes"] for r in sel),
                              astc6x6=sum(astc_bytes(r["w"], r["h"],
                                          r["mips"], r["slices"], 6)
                                          for r in sel))
    out["0"]["name_classes"] = classes
    return out

def raw_channel_stats():
    E = ENTRIES
    want = [
        ("enum0 Irr", [r for r in E if r["enum"] == 0 and
                       r["name"].lower().startswith("irr")], 4),
        ("enum0 mask", [r for r in E if r["enum"] == 0 and
                        "mask" in r["name"].lower()], 4),
        ("enum0 wave", [r for r in E if r["enum"] == 0 and
                        "wave" in r["name"].lower()], 4),
        ("enum7 font", [r for r in E if r["enum"] == 7 and
                        "sans" in r["name"].lower()], 1),
        ("enum8 height small", [r for r in E if r["enum"] == 8 and
                                r["w"] <= 64], 1),
        ("enum9 worldao small", [r for r in E if r["enum"] == 9 and
                                 r["w"] <= 128], 2),
    ]
    out = []
    for label, sel, bpp in want:
        for rec in pick(sel, 2, max_entry=8_000_000, median=True):
            chain = extract(rec)
            ms = mip_sizes(rec["w"], rec["h"], rec["mips"], rec["enum"])
            mip0 = chain[:ms[0]]
            lanes = []
            for lane in range(bpp):
                vals = mip0[lane::bpp]
                lanes.append(dict(
                    mean=round(sum(vals) / len(vals), 1),
                    min=min(vals), max=max(vals),
                    distinct=len(set(vals)),
                    frac255=round(vals.count(255) / len(vals), 4),
                    frac0=round(vals.count(0) / len(vals), 4)))
            out.append(dict(label=label, name=rec["name"],
                            enum=rec["enum"], w=rec["w"], h=rec["h"],
                            mips=rec["mips"], lanes=lanes))
    return out

def size_math_crosscheck():
    """Recompute phase34 ASTC totals from entries; compare to meta."""
    meta = ENUM["meta"]
    bc = [r for r in ENTRIES if r["enum"] in (2, 3, 4, 5)]
    got = {f"{b}x{b}": sum(astc_bytes(r["w"], r["h"], r["mips"],
           r["slices"], b) for r in bc) for b in (4, 5, 6, 8)}
    assert got == meta["astc_unique_bc_enums"], (got,
                                                 meta["astc_unique_bc_enums"])
    proxy = sum(astc_bytes(r["w"], r["h"], r["mips"], r["slices"],
                6 if r["enum"] in (2, 3) else 4) for r in bc)
    return dict(astc_bc_totals=got, proxy_6x6_4x4=proxy,
                unique_total=len(ENTRIES),
                unique_bytes=sum(r["chain_bytes"] for r in ENTRIES))

def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=str(ROOT /
                                         "build/data/astc_phase35.json"))
    args = ap.parse_args(argv)
    t0 = time.time()
    result = dict(
        encoder=encoder_check(),
        bc_synthetic_checks=bc_synthetic(),
        size_math=size_math_crosscheck(),
        samples=sample_chains(),
        alpha_enum3=alpha_census(3),
        alpha_enum2_control=alpha_census(2),
        raw=raw_census(),
        raw_channels=raw_channel_stats(),
        elapsed_s=round(time.time() - t0, 1))
    Path(args.out).write_text(json.dumps(result, indent=1))
    print(json.dumps(result, indent=1))
    print(f"wrote {args.out}")
    return 0

if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
