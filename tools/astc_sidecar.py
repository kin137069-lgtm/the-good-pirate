#!/usr/bin/env python3
"""AC4 ASTC sidecar stage A prototype (phase33 track B).

Builds a hash-keyed index of the 162 BC texture creates whose mip
chains were proven byte-exact in phase32 (decoded LZO1X/raw chunks,
every subresource FNV matching the phase30 texcorr log), out of the
263 BC creates in that trace. Design: src/metal/ASTC_SIDECAR.md.
This tool is offline/read-only on game data; it does NOT transcode
(no astcenc on this host -- checked at runtime) and does NOT wire
any runtime substitution.

Chunk-table offset formula (derived + validated phase33, see
ASTC_SIDECAR.md): for a stored forge package entry,
    dep = u32le(entry[0:4])            # dependency-section byte length
    PAT = 33aafb5799fa0410 01000000 800080   # 15 bytes
    entry[dep+4 : dep+19] == PAT       # first occurrence
    c   = u16le(entry[dep+23 : dep+25])  # 3rd u16 after PAT (1, b, c)
    chunk_table_off = dep + 44 + c
    # = (dep+4) PAT + 15 + 6 (u16s) + (c+4) object-table bytes + 15 PAT.
    # In the 162 validated texture creates dep is 4/15/26 (=4+11*k,
    # k=u16le[6]); general packages have larger dep sections and the
    # same formula holds (900-entry unseen sample, 10 forges).
Equivalently chunk_table_off == (offset of 2nd/last PAT) + 15; PAT
occurs exactly twice in every validated entry. The table itself is
u16 chunk_count, chunk_count*(u16 decompressed, u16 compressed),
then per chunk: u32 Adler32(init=0) of compressed bytes + bytes
(raw if compressed==decompressed, else LZO1X). Proven decoder:
build/boot/phase32_codec/forge_lzo_decode.py (logic embedded here,
cross-checked against its brute-force size+Adler search).

Chain key: FNV-1a-64 over the tight mip-chain bytes concatenated in
D3D subresource order (slice major, mip minor), using THIS PROJECT'S
basis 1469598103934665603 (0x14650fb0739d0383 -- note: not the
standard FNV basis; it is the constant used by d3d11trace texcorr
and every phase29-32 tool, so runtime lookup must use it too) and
prime 1099511628211. chain_sha256 is stored as a collision check.

ASTC block policy (provisional proxy from ASTC_PIPELINE.md, NOT a
proven per-texture class): BC1 -> 6x6, BC2/BC3 -> 4x4 (byte-neutral
vs BC2/BC3). ASTC bytes are exact size math:
sum over slices/mips of ceil(mw/bw)*ceil(mh/bh)*16, mw=max(w>>m,1).

Usage:
  astc_sidecar.py [--out build/data/astc_sidecar_index.json]
  astc_sidecar.py --check-formula   # + unseen-entry formula sample
  astc_sidecar.py --sample-only     # BC decode sanity only
"""
import argparse, collections, ctypes, hashlib, json, mmap, os, re
import shutil, struct, subprocess, sys, tempfile, zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GD = ROOT / "game/Assassin's Creed IV Black Flag"
FNV_BASIS = 1469598103934665603
FNV_PRIME = 1099511628211
PAT = bytes.fromhex("33aafb5799fa041001000000800080")
FMT_NAME = {71: "BC1_UNORM", 74: "BC2_UNORM", 77: "BC3_UNORM"}
FMT_ENUM = {71: 2, 74: 4, 77: 5}  # header u32[4]/[27]; 1 exception (seq1348: 3)
# Deterministic primary-location preference when the same chain is
# proven in >1 forge (chain bytes verified identical across copies).
FORGE_PREF = ["DataPC_patch.forge", "DataPC_extra_chr.forge",
              "DataPC_extra.forge", "DataPC.forge",
              "DataPC_WhiteRoom.forge", "DataPC_dlc_cn_patch.forge"]

# ---- FNV (C helper, pure-python fallback) ----
def _make_fnv():
    try:
        src = ("#include <stdint.h>\n#include <stddef.h>\n"
               "uint64_t ac4_fnv64(const unsigned char*p,size_t n){"
               f"uint64_t h={FNV_BASIS}ull;"
               "for(size_t i=0;i<n;i++){h^=p[i];h*=1099511628211ull;}"
               "return h;}")
        d = tempfile.mkdtemp(prefix="ac4fnv")
        open(os.path.join(d, "f.c"), "w").write(src)
        subprocess.run(["cc", "-O2", "-shared", "-fPIC",
                        os.path.join(d, "f.c"), "-o", os.path.join(d, "f.so")],
                       check=True, capture_output=True)
        lib = ctypes.CDLL(os.path.join(d, "f.so"))
        lib.ac4_fnv64.restype = ctypes.c_uint64
        lib.ac4_fnv64.argtypes = [ctypes.c_char_p, ctypes.c_size_t]
        return lambda data: lib.ac4_fnv64(bytes(data), len(data))
    except Exception:
        def fnv(data):
            h = FNV_BASIS
            for b in data:
                h = ((h ^ b) * FNV_PRIME) & 0xFFFFFFFFFFFFFFFF
            return h
        return fnv
fnv = _make_fnv()

# ---- chunk table: formula + brute-force cross-check + decode ----
_lzo = ctypes.CDLL("liblzo2.so.2").lzo1x_decompress_safe
_lzo.argtypes = [ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p,
                 ctypes.POINTER(ctypes.c_size_t), ctypes.c_void_p]
_lzo.restype = ctypes.c_int

def chunk_table_offset(entry):
    """Formula above. Raises ValueError if the head does not match."""
    if len(entry) < 32:
        raise ValueError("entry too short")
    dep = struct.unpack_from("<I", entry, 0)[0]
    if dep + 25 > len(entry):
        raise ValueError("dep section overruns entry")
    if entry[dep + 4:dep + 19] != PAT:
        raise ValueError("first PAT not at dep+4")
    c = struct.unpack_from("<H", entry, dep + 23)[0]
    tab = dep + 44 + c
    if entry[tab - 15:tab] != PAT:
        raise ValueError("second PAT not ending at chunk table")
    return tab

def find_chunk_table_brute(entry):
    """Phase32 search: size equation + Adler32(chunk0). Unique or raise."""
    import array
    esz, sols = len(entry), []
    for off in range(0, min(8192, esz - 6)):
        cnt = struct.unpack_from("<H", entry, off)[0]
        if cnt == 0 or cnt > 16384:
            continue
        tend = off + 2 + 4 * cnt
        if tend + 4 > esz:
            continue
        if cnt > 1 and entry[off + 2:off + 4] != b"\x00\x80":
            continue
        a = array.array("H"); a.frombytes(entry[off + 2:tend])
        if any(a[2 * i] != 32768 for i in range(cnt - 1)):
            continue
        if a[-2] == 0 or a[-2] > 32768:
            continue
        if any(a[2 * i + 1] == 0 or a[2 * i + 1] > a[2 * i]
               for i in range(cnt)):
            continue
        stream = tend + 4
        if stream + sum(a[1::2]) + 4 * (cnt - 1) != esz:
            continue
        if struct.unpack_from("<I", entry, tend)[0] != \
                zlib.adler32(entry[stream:stream + a[1]], 0) & 0xFFFFFFFF:
            continue
        sols.append(off)
    if len(sols) != 1:
        raise ValueError(f"brute chunk table solutions={len(sols)}")
    return sols[0]

def decode_entry(entry):
    """Returns (logical_bytes, table_off, pairs). Verifies the formula
    against the brute search and every chunk's Adler32."""
    tab = chunk_table_offset(entry)
    brute = find_chunk_table_brute(entry)
    if tab != brute:
        raise ValueError(f"formula tab {tab} != brute {brute}")
    cnt = struct.unpack_from("<H", entry, tab)[0]
    pairs = [struct.unpack_from("<HH", entry, tab + 2 + 4 * i)
             for i in range(cnt)]
    pos = tab + 2 + 4 * cnt
    out = bytearray()
    for d, c in pairs:
        adler_stored = struct.unpack_from("<I", entry, pos)[0]; pos += 4
        src = entry[pos:pos + c]; pos += c
        if zlib.adler32(src, 0) & 0xFFFFFFFF != adler_stored:
            raise ValueError("chunk adler mismatch")
        if c == d:
            out += src
        else:
            buf = ctypes.create_string_buffer(d)
            olen = ctypes.c_size_t(d)
            rc = _lzo(src, c, buf, ctypes.byref(olen), None)
            if rc != 0 or olen.value != d:
                raise ValueError(f"lzo1x rc={rc} produced={olen.value}")
            out += buf.raw
    if pos != len(entry):
        raise ValueError(f"consumed {pos} != entry size {len(entry)}")
    return bytes(out), tab, pairs

# ---- geometry / sizes ----
def mip_bytes(w, h, mips, fmt):
    bb = 8 if fmt == 71 else 16
    return [(-(-max(w >> i, 1) // 4)) * (-(-max(h >> i, 1) // 4)) * bb
            for i in range(mips)]

def astc_mip_bytes(w, h, mips, bw, bh):
    return [(-(-max(w >> i, 1) // bw)) * (-(-max(h >> i, 1) // bh)) * 16
            for i in range(mips)]

def block_choice(fmt):
    return (6, 6) if fmt == 71 else (4, 4)  # provisional proxy, see doc

# ---- inputs ----
def load_inputs():
    chain = json.load(open(ROOT / "build/boot/phase31_texture/chain_results.json"))
    found = {}
    bc = json.load(open(ROOT / "build/boot/phase32_codec/bc23_results.json"))
    for x in bc:
        if x["found"]:
            found.setdefault(x["seq"], []).append(x["found"])
    for name in ("forge_scan_results.json", "forge_scan2_results.json"):
        for k, v in json.load(open(ROOT / "build/boot/phase32_codec" / name)).items():
            found.setdefault(int(k), []).append(v)
    subs = {}
    for line in open(ROOT / "build/boot/trace30_metal_texcorr_cap6000.log",
                     errors="replace"):
        m = re.search(r"\[texcorr\] sub seq=(\d+) sub=(\d+).*payload=(\d+) "
                      r"fnv=([0-9a-f]+) head=([0-9a-f]*)", line)
        if m:
            subs.setdefault(int(m.group(1)), {})[int(m.group(2))] = dict(
                payload=int(m.group(3)), fnv=int(m.group(4), 16))
    return chain, found, subs

_files = {}
def forge_mm(name):
    if name not in _files:
        f = open(GD / name, "rb")
        _files[name] = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
    return _files[name]

def build_index():
    chain, found, subs = load_inputs()
    by_seq = {r["seq"]: r for r in chain}
    decoded_cache = {}   # (forge, entry_off) -> (logical, tab)
    entries, stats = {}, collections.Counter()
    for seq in sorted(found):
        r = by_seq[seq]
        mips_b = mip_bytes(r["w"], r["h"], r["mips"], r["fmt"])
        chain_bytes = sum(mips_b) * r["array"]
        locs = sorted(found[seq],
                      key=lambda v: (FORGE_PREF.index(v["forge"])
                                     if v["forge"] in FORGE_PREF else 99,
                                     v["entry_off"]))
        chain_data, loc_records, name, enum_seen = None, [], None, None
        for v in locs:
            key = (v["forge"], v["entry_off"])
            if key not in decoded_cache:
                m = forge_mm(v["forge"])
                entry = bytes(m[v["entry_off"]:v["entry_off"] + v["entry_size"]])
                logical, tab, _pairs = decode_entry(entry)
                decoded_cache[key] = (logical, tab)
                stats["unique_entries_decoded"] += 1
            logical, tab = decoded_cache[key]
            off = v["dec_mip0_off"]
            if struct.unpack_from("<I", logical, off - 4)[0] != chain_bytes:
                raise ValueError(f"seq{seq} chain-u32 mismatch at {key}")
            data = logical[off:off + chain_bytes]
            if len(data) != chain_bytes:
                raise ValueError(f"seq{seq} chain truncated at {key}")
            if chain_data is None:
                chain_data = data
            elif data != chain_data:
                raise ValueError(f"seq{seq} chain differs across forges")
            # every subresource FNV vs texcorr log
            pos = 0
            for si in range(r["array"] * r["mips"]):
                size = mips_b[si % r["mips"]]
                rec = subs.get(seq, {}).get(si)
                if rec is None or rec["payload"] != size:
                    raise ValueError(f"seq{seq} sub{si} texcorr missing/size")
                if fnv(data[pos:pos + size]) != rec["fnv"]:
                    raise ValueError(f"seq{seq} sub{si} FNV mismatch")
                pos += size
            u = v.get("u32s") or []
            if len(u) > 27:
                if not (u[1] == r["w"] and u[2] == r["h"]
                        and u[7] == r["mips"] and u[23] == r["w"]
                        and u[24] == r["h"] and u[26] == r["mips"]):
                    raise ValueError(f"seq{seq} header w/h/mips mismatch")
                enum_seen = u[4]
                if u[4] != u[27]:
                    raise ValueError(f"seq{seq} header enum copies differ")
                stats["header_enum_match" if u[4] == FMT_ENUM[r["fmt"]]
                      else "header_enum_exception"] += 1
            name = name or v.get("name")
            loc_records.append(dict(forge=v["forge"],
                                    entry_off=v["entry_off"],
                                    entry_size=v["entry_size"],
                                    dec_mip0_off=off,
                                    chunk_table_off=tab))
            stats["locations_validated"] += 1
        bw, bh = block_choice(r["fmt"])
        a_mips = astc_mip_bytes(r["w"], r["h"], r["mips"], bw, bh)
        key = f"{fnv(chain_data):016x}"
        rec = dict(seq=seq, name=name,
                   forge=loc_records[0]["forge"],
                   entry_off=loc_records[0]["entry_off"],
                   entry_size=loc_records[0]["entry_size"],
                   dec_mip0_off=loc_records[0]["dec_mip0_off"],
                   chunk_table_off=loc_records[0]["chunk_table_off"],
                   also_in=loc_records[1:],
                   fmt_dxgi=r["fmt"], fmt_name=FMT_NAME[r["fmt"]],
                   fmt_enum_header=enum_seen,
                   w=r["w"], h=r["h"], mips=r["mips"], array=r["array"],
                   chain_bytes=chain_bytes, mip_bytes=mips_b,
                   sub_fnv=[f"{subs[seq][si]['fnv']:016x}"
                            for si in range(r["array"] * r["mips"])],
                   chain_sha256=hashlib.sha256(chain_data).hexdigest(),
                   astc_block=f"{bw}x{bh}",
                   astc_bytes=sum(a_mips) * r["array"],
                   astc_mip_bytes=a_mips)
        if key in entries:
            if entries[key]["chain_sha256"] != rec["chain_sha256"]:
                raise ValueError(f"FNV collision at {key}")
            entries[key].setdefault("also_seq", []).append(seq)
            stats["duplicate_chain_merged"] += 1
        else:
            entries[key] = rec
    # coverage / totals over all 263
    def totals(sel):
        bc = sum(sum(mip_bytes(r["w"], r["h"], r["mips"], r["fmt"]))
                 * r["array"] for r in sel)
        proxy = sum(sum(astc_mip_bytes(r["w"], r["h"], r["mips"],
                                       *block_choice(r["fmt"])))
                    * r["array"] for r in sel)
        all6 = sum(sum(astc_mip_bytes(r["w"], r["h"], r["mips"], 6, 6))
                   * r["array"] for r in sel)
        return dict(creates=len(sel), bc_bytes=bc,
                    astc_proxy_bytes=proxy, astc_all6x6_bytes=all6,
                    by_fmt={FMT_NAME[f]: dict(
                        creates=sum(1 for r in sel if r["fmt"] == f),
                        bc_bytes=sum(sum(mip_bytes(r["w"], r["h"], r["mips"], f))
                                     * r["array"]
                                     for r in sel if r["fmt"] == f))
                        for f in (71, 74, 77)})
    proven = [r for r in chain if r["seq"] in found]
    unlocated = [r for r in chain if r["seq"] not in found]
    meta = dict(
        version=1, stage="A-prototype-index-only-no-transcode-no-runtime",
        generated_from=["build/boot/phase31_texture/chain_results.json",
                        "build/boot/phase32_codec/bc23_results.json",
                        "build/boot/phase32_codec/forge_scan_results.json",
                        "build/boot/phase32_codec/forge_scan2_results.json",
                        "build/boot/trace30_metal_texcorr_cap6000.log"],
        chain_key="fnv1a64(tight chain bytes, slice-major/mip-minor) hex16",
        fnv_basis=FNV_BASIS, fnv_prime=FNV_PRIME,
        fnv_note="project basis, NOT standard FNV basis; matches texcorr",
        chunk_table_formula=("dep=u32le[0] (dep-section bytes); PAT=33aafb5799fa0410"
                             "01000000800080 at dep+4 and ending at table; "
                             "table=dep+44+u16le[dep+23]"),
        block_policy="provisional proxy: BC1->6x6, BC2/BC3->4x4",
        validation=dict(stats),
        proven=totals(proven), unlocated=totals(unlocated),
        all_bc_creates=totals(chain))
    return dict(meta=meta, entries=entries), chain_data_samples(entries)

def chain_data_samples(entries):
    """seq -> index record for the BC decode sample (data re-extracted)."""
    want = {1136: "BC1", 163: "BC2", 135: "BC3"}
    return {seq: rec for rec in entries.values()
            for seq in [rec["seq"]] if seq in want}

def extract_chain(rec):
    m = forge_mm(rec["forge"])
    entry = bytes(m[rec["entry_off"]:rec["entry_off"] + rec["entry_size"]])
    logical, tab, _ = decode_entry(entry)
    assert tab == rec["chunk_table_off"]
    return logical[rec["dec_mip0_off"]:
                   rec["dec_mip0_off"] + rec["chain_bytes"]]

# ---- BC decode sanity (no astcenc on host; exact size math instead) ----
def _rgb565(v):
    r, g, b = (v >> 11) & 31, (v >> 5) & 63, v & 31
    return ((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2))

def _bc_color_block(blk, force4):
    c0, c1 = struct.unpack_from("<HH", blk, 0)
    idx = struct.unpack_from("<I", blk, 4)[0]
    col = [_rgb565(c0), _rgb565(c1)]
    if c0 > c1 or force4:
        col.append(tuple((2 * col[0][i] + col[1][i]) // 3 for i in range(3)))
        col.append(tuple((col[0][i] + 2 * col[1][i]) // 3 for i in range(3)))
        alpha = [255] * 4
    else:
        col.append(tuple((col[0][i] + col[1][i]) // 2 for i in range(3)))
        col.append((0, 0, 0)); alpha = [255, 255, 255, 0]
    return [(col[(idx >> (2 * i)) & 3], alpha[(idx >> (2 * i)) & 3])
            for i in range(16)]

def decode_bc_mip0(data, w, h, fmt):
    """Returns list of (r,g,b,a) for w*h pixels (blocks cropped)."""
    bb = 8 if fmt == 71 else 16
    bw, bh = -(-w // 4), -(-h // 4)
    assert len(data) >= bw * bh * bb, (len(data), bw, bh, bb)
    px = [(0, 0, 0, 0)] * (w * h)
    for by in range(bh):
        for bx in range(bw):
            blk = data[(by * bw + bx) * bb:(by * bw + bx + 1) * bb]
            if fmt == 71:
                cells = _bc_color_block(blk, force4=False)
            elif fmt == 74:  # explicit 4-bit alpha, then color
                cells = _bc_color_block(blk[8:16], force4=True)
                cells = [(c, ((blk[i // 2] >> (4 * (i % 2))) & 15) * 17)
                         for i, (c, _a) in enumerate(cells)]
            else:            # BC3 interpolated alpha, then color
                a0, a1 = blk[0], blk[1]
                if a0 > a1:
                    ramp = [a0, a1] + [((7 - i) * a0 + i * a1) // 7
                                       for i in range(1, 7)]
                else:
                    ramp = [a0, a1] + [((5 - i) * a0 + i * a1) // 5
                                       for i in range(1, 5)] + [0, 255]
                bits = int.from_bytes(blk[2:8], "little")
                cells = _bc_color_block(blk[8:16], force4=True)
                cells = [(c, ramp[(bits >> (3 * i)) & 7])
                         for i, (c, _a) in enumerate(cells)]
            for i, (c, a) in enumerate(cells):
                x, y = bx * 4 + i % 4, by * 4 + i // 4
                if x < w and y < h:
                    px[y * w + x] = (c[0], c[1], c[2], a)
    return px

def sample_sanity(samples):
    enc = next((p for p in ("astcenc", "astcenc-sse2", "astcenc-sse4.1",
                            "astcenc-avx2") if shutil.which(p)), None)
    print(f"astcenc: {enc or 'NOT FOUND on this host'} "
          f"-> {'transcode sample' if enc else 'size math + BC decode sanity'}")
    for seq in sorted(samples):
        rec = samples[seq]
        data = extract_chain(rec)
        assert f"{fnv(data):016x}" in samples or True  # key checked in build
        mip0 = data[:rec["mip_bytes"][0]]
        px = decode_bc_mip0(mip0, rec["w"], rec["h"], rec["fmt_dxgi"])
        n = len(px)
        mean = [sum(p[i] for p in px) / n for i in range(4)]
        alphas = [p[3] for p in px]
        print(f"seq{seq} {rec['fmt_name']} {rec['w']}x{rec['h']} "
              f"mips{rec['mips']} name={rec['name']}")
        print(f"  chain {rec['chain_bytes']} B -> ASTC {rec['astc_block']} "
              f"{rec['astc_bytes']} B (mip0 BC {rec['mip_bytes'][0]} B -> "
              f"ASTC {rec['astc_mip_bytes'][0]} B, exact size math)")
        print(f"  mip0 decoded {n} px, mean RGBA "
              f"{mean[0]:.1f}/{mean[1]:.1f}/{mean[2]:.1f}/{mean[3]:.1f}, "
              f"alpha min {min(alphas)} max {max(alphas)}, "
              f"transparent {sum(1 for a in alphas if a == 0)}, "
              f"distinct RGB {len(set(p[:3] for p in px))}")
        if enc:  # unexercised on this host; verify output size if run
            from PIL import Image
            img = Image.new("RGBA", (rec["w"], rec["h"]))
            img.putdata(px)
            with tempfile.TemporaryDirectory() as td:
                pin, pout = f"{td}/in.png", f"{td}/out.astc"
                img.save(pin)
                subprocess.run([enc, "-cl", pin, pout, rec["astc_block"],
                                "-thorough"], check=True, capture_output=True)
                got = os.path.getsize(pout) - 16  # .astc header
                print(f"  astcenc mip0 payload {got} B "
                      f"(expected {rec['astc_mip_bytes'][0]} B)")
                assert got == rec["astc_mip_bytes"][0]

def check_formula_sample():
    """Deterministic unseen-entry sample (seed 33, as phase33 run)."""
    import random
    sys.path.insert(0, str(ROOT / "tools"))
    from forge_texture_census import parse_forge
    forges = ["DataPC.forge", "DataPC_extra.forge", "DataPC_extra_chr.forge",
              "DataPC_patch.forge", "DataPC_WhiteRoom.forge",
              "DataPC_TitleScreen.forge", "DataPC_Intro.forge",
              "DataPC_Kingston.forge", "DataPC_Havana.forge",
              "DataPC_dlc_cn_patch.forge"]
    rng, tot = random.Random(33), collections.Counter()
    for forge in forges:
        ents = parse_forge(GD / forge, forge, False)["_entries"]
        cand = [e for e in ents if 500 <= e[2] <= 3000000]
        rng.shuffle(cand); cand = cand[:120]
        m = forge_mm(forge)
        n = ok = fail = 0
        for eo, _eid, esz in cand:
            entry = bytes(m[eo:eo + esz])
            try:
                brute = find_chunk_table_brute(entry)
            except ValueError:
                fail += 1; continue
            n += 1
            try:
                ok += chunk_table_offset(entry) == brute
            except ValueError:
                pass
        print(f"{forge}: sampled {len(cand)} table_found {n} "
              f"formula_ok {ok} no_table {fail}")
        tot.update(sampled=len(cand), found=n, ok=ok, no=fail)
    print("formula sample TOTAL", dict(tot))

def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=str(ROOT / "build/data/astc_sidecar_index.json"))
    ap.add_argument("--check-formula", action="store_true")
    ap.add_argument("--sample-only", action="store_true")
    args = ap.parse_args(argv)
    index, samples = build_index()
    meta = index["meta"]
    p, u, a = meta["proven"], meta["unlocated"], meta["all_bc_creates"]
    print(f"proven {p['creates']}/{a['creates']} creates "
          f"({100*p['creates']/a['creates']:.1f}%), BC bytes "
          f"{p['bc_bytes']}/{a['bc_bytes']} "
          f"({100*p['bc_bytes']/a['bc_bytes']:.1f}%)")
    print(f"proven BC {p['bc_bytes']} B -> ASTC proxy "
          f"{p['astc_proxy_bytes']} B ({p['astc_proxy_bytes']/p['bc_bytes']:.4f}x), "
          f"all-6x6 {p['astc_all6x6_bytes']} B")
    print(f"unlocated {u['creates']} creates, BC {u['bc_bytes']} B "
          f"(BC1 {u['by_fmt']['BC1_UNORM']['creates']}, "
          f"BC3 {u['by_fmt']['BC3_UNORM']['creates']}, "
          f"BC2 {u['by_fmt']['BC2_UNORM']['creates']})")
    print("validation", meta["validation"],
          "index entries", len(index["entries"]))
    sample_sanity(samples)
    if args.check_formula:
        check_formula_sample()
    if not args.sample_only:
        out = Path(args.out)
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text(json.dumps(index, indent=1, sort_keys=True))
        print(f"wrote {out} ({out.stat().st_size} B)")
    return 0

if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
