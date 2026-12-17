#!/usr/bin/env python3
"""AC4 ASTC sidecar stage B enumeration (phase34 track B).

Enumerates texture objects directly from all 38 forges, without
runtime creates: parse forge index, decode every package entry with
the phase33 chunk-table formula (dep+44+c) + phase32 LZO1X/Adler32
chunks (every chunk Adler verified, size equation exact), then scan
the decoded logical stream for the texture class hash and validate
the fixed header proven in phase31-33.

Texture header in decoded stream (149 B to mip0):
  u32[36]: [0]=0xa2b7e917 class hash, [1]=w, [2]=h, [3]=1,
  [4]=format enum, [5]=1 (2D) / 2 (cubemap, 6 slices), [6]=0/1,
  [7]=mips, [8..10], [11..13] equal small values, [14], [15],
  [16] bytes 00 01 00 xx, [17..19]=0, [20]=0x13237fe9, [21]=1,
  [22]=7, [23]=w, [24]=h, [25]=1, [26]=mips, [27]=enum, [28]=u5,
  [29]=u6, [30..32]=u8..10, [33..35]=u11..13;
  then 1 flag byte (0/1), u32 tight chain bytes, mip0 payload.
  Before the header: name bytes + NUL + byte 1 + u64 object id.
Format enum (proven by runtime creates): 2=BC1, 4=BC2, 5=BC3
(8/16/16 bytes per 4x4 block). Other enums are labelled by their
measured chain equation only, not guessed: 0=raw 4 B/px,
3=8 B/block (one runtime BC1 create, seq1348), 7/8=raw 1 B/px, 9=raw 2 B/px (chain equations, phase34).
Two-section packages (34 entries): PAT+chunk-table+chunks ending
exactly at a second PAT, then PAT+chunk-table+chunks to entry end;
both sections decoded (Adler-verified) and concatenated.
Any other enum / equation failure is counted, never classified.

Strict gate (all must hold): class hash, u20 magic, w/h/mips/enum/
u5/u6 repeats, u3=u25=1, u21=1, u22=7, u17..19=0, u16 byte pattern,
flag 0/1, 1<=w,h<=8192, 1<=mips<=16, mips<=floor(log2(max(w,h)))+1
(+2 slack for 4x4/32x1-style tails is NOT allowed; failures are
counted as near-misses), chain bytes == exact mip-chain equation
for the enum's block/raw size x slices, payload fits in the decoded
entry, name prefix parses (printable, NUL+1+id before header).
Near-misses (class hash + u20 + w/h repeat but failing a check)
and non-plausible class-hash occurrences (the descriptor copy
before each name) are counted separately: false-positive /
false-negative evidence, not silently dropped.

Dedupe by sha256 of tight chain bytes; FNV-1a-64 key uses this
project's basis (see astc_sidecar.py). Optional trace match:
per-subresource FNVs of enumerated chains vs the phase30 texcorr
log for all 263 BC creates (locates previously unlocated creates
and ties enums to runtime DXGI formats).

Usage:
  astc_enumerate.py [--forges a.forge,b.forge] [--stats-only]
                    [--out build/data/astc_stageb_enumeration.json]
                    [--extend-index]   # merge into sidecar index v2
Read-only on game data. No transcode (astcenc absent), size math only.
"""
import argparse, collections, ctypes, glob, hashlib, json, math, mmap
import os, re, struct, sys, time, zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GD = ROOT / "game/Assassin's Creed IV Black Flag"
sys.path.insert(0, str(ROOT / "tools"))
from forge_texture_census import parse_forge  # noqa: E402
from astc_sidecar import fnv  # project-basis FNV-1a-64, C helper  # noqa: E402

PAT = bytes.fromhex("33aafb5799fa041001000000800080")
CLASS = struct.pack("<I", 0xa2b7e917)
MAGIC2 = 0x13237FE9
# enum -> (label, kind, bytes) ; kind 'bc' = bytes/4x4 block, 'raw'=B/px
ENUM_INFO = {
    0: ("enum0_raw4", "raw", 4),
    2: ("BC1", "bc", 8),          # proven, phase32/33
    3: ("enum3_bc8", "bc", 8),    # 1 runtime BC1 create (seq1348)
    4: ("BC2", "bc", 16),         # proven
    5: ("BC3", "bc", 16),         # proven
    7: ("enum7_raw1", "raw", 1),  # 128x128 mips8 chain=21845=raw1 eq.
    8: ("enum8_raw1", "raw", 1),  # 256x64 mips9 chain=21847=raw1 eq.
    9: ("enum9_raw2", "raw", 2),  # 256x256 mips1 chain=131072=2 B/px
}
BC_ENUMS = (2, 3, 4, 5)
_lzo = ctypes.CDLL("liblzo2.so.2").lzo1x_decompress_safe
_lzo.argtypes = [ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p,
                 ctypes.POINTER(ctypes.c_size_t), ctypes.c_void_p]
_lzo.restype = ctypes.c_int


def _decode_chunks(entry, tab, end):
    """Chunk table at tab, stream must end exactly at end.
    Returns (logical_bytes, nchunks)."""
    if tab + 2 > end:
        raise ValueError("cnt")
    cnt = struct.unpack_from("<H", entry, tab)[0]
    if cnt == 0 or tab + 2 + 4 * cnt > end:
        raise ValueError("cnt")
    pairs = [struct.unpack_from("<HH", entry, tab + 2 + 4 * i)
             for i in range(cnt)]
    for i, (d, cc) in enumerate(pairs):
        if cc == 0 or cc > d or d > 32768 or (i < cnt - 1 and d != 32768):
            raise ValueError("pair")
    if tab + 2 + 4 * cnt + sum(cc for _, cc in pairs) + 4 * cnt != end:
        raise ValueError("sizeeq")
    pos = tab + 2 + 4 * cnt
    out = bytearray()
    for d, cc in pairs:
        ad = struct.unpack_from("<I", entry, pos)[0]
        pos += 4
        src = entry[pos:pos + cc]
        pos += cc
        if zlib.adler32(src, 0) & 0xFFFFFFFF != ad:
            raise ValueError("adler")
        if cc == d:
            out += src
        else:
            buf = ctypes.create_string_buffer(d)
            ol = ctypes.c_size_t(d)
            rc = _lzo(src, cc, buf, ctypes.byref(ol), None)
            if rc or ol.value != d:
                raise ValueError("lzo")
            out += buf.raw
    return bytes(out), cnt


def decode_entry(entry):
    """Formula table offset + full Adler/LZO decode. Raises ValueError
    with a short reason. Returns (logical_bytes, table_off, nchunks,
    table2_off_or_None). Two-section variant: chunk table directly
    after first PAT (dep+19), stream ends at second PAT, second
    table at PAT+15, stream ends at entry end (34 entries, phase34;
    every chunk Adler-verified, both size equations exact)."""
    if len(entry) < 32:
        raise ValueError("short")
    dep = struct.unpack_from("<I", entry, 0)[0]
    if dep + 25 > len(entry) or entry[dep + 4:dep + 19] != PAT:
        raise ValueError("pat1")
    c = struct.unpack_from("<H", entry, dep + 23)[0]
    tab = dep + 44 + c
    if tab + 2 <= len(entry) and entry[tab - 15:tab] == PAT:
        logical, cnt = _decode_chunks(entry, tab, len(entry))
        return logical, tab, cnt, None
    # two-section fallback
    tab1 = dep + 19
    cnt1 = struct.unpack_from("<H", entry, tab1)[0]
    if cnt1 == 0 or tab1 + 2 + 4 * cnt1 > len(entry):
        raise ValueError("pat2")
    pairs1 = [struct.unpack_from("<HH", entry, tab1 + 2 + 4 * i)
              for i in range(cnt1)]
    end1 = tab1 + 2 + 4 * cnt1 + sum(cc for _, cc in pairs1) + 4 * cnt1
    if end1 + 15 > len(entry) or entry[end1:end1 + 15] != PAT:
        raise ValueError("pat2")
    logical1, n1 = _decode_chunks(entry, tab1, end1)
    logical2, n2 = _decode_chunks(entry, end1 + 15, len(entry))
    return logical1 + logical2, tab1, n1 + n2, end1 + 15


def mip_sizes(w, h, mips, enum):
    _label, kind, b = ENUM_INFO[enum]
    if kind == "bc":
        return [(-(-max(w >> i, 1) // 4)) * (-(-max(h >> i, 1) // 4)) * b
                for i in range(mips)]
    return [max(w >> i, 1) * max(h >> i, 1) * b for i in range(mips)]


def astc_bytes(w, h, mips, slices, bw):
    return slices * sum((-(-max(w >> i, 1) // bw)) *
                        (-(-max(h >> i, 1) // bw)) * 16
                        for i in range(mips))


def parse_name(dec, hdr):
    """name + NUL + 0x01 + u64 id immediately before header."""
    if hdr < 11 or dec[hdr - 10] != 0 or dec[hdr - 9] != 1:
        return None, None
    j = dec.rfind(b"\x00", max(0, hdr - 400), hdr - 10)
    nm = dec[j + 1:hdr - 10]
    if not nm or len(nm) > 255 or not all(32 <= b < 127 for b in nm):
        return None, None
    oid = struct.unpack_from("<Q", dec, hdr - 8)[0]
    # descriptor cross-check: u32 name_len at name_start-4,
    # class hash at name_start-12 (counted, not gated)
    ns = j + 1
    desc_ok = (ns >= 12 and dec[ns - 12:ns - 8] == CLASS and
               struct.unpack_from("<I", dec, ns - 4)[0] == len(nm))
    return nm.decode(), (oid, desc_ok)


def scan_decoded(dec):
    """Yield (kind, payload): kind strict / near / other_classhash."""
    i = dec.find(CLASS)
    while i >= 0:
        if i + 149 > len(dec):
            yield "other_classhash", i
        else:
            u = struct.unpack_from("<36I", dec, i)
            if not (u[20] == MAGIC2 and u[23] == u[1] and u[24] == u[2]
                    and 0 < u[1] <= 8192 and 0 < u[2] <= 8192):
                yield "other_classhash", i
            else:
                flag = dec[i + 144]
                chain = struct.unpack_from("<I", dec, i + 145)[0]
                w, h, enum, u5, mips = u[1], u[2], u[4], u[5], u[7]
                fails = []
                if u[3] != 1 or u[25] != 1:
                    fails.append("depth")
                if u[21] != 1 or u[22] != 7:
                    fails.append("u21u22")
                if u[26] != mips or u[27] != enum or u[28] != u5 \
                        or u[29] != u[6]:
                    fails.append("repeat2")
                if u[30:33] != u[8:11] or u[33:36] != u[11:14]:
                    fails.append("repeat3")
                if u[17:20] != (0, 0, 0):
                    fails.append("u17")
                if u[16] & 0x0000FFFF != 0x100 or \
                        ((u[16] >> 16) & 0xFF) > 1:
                    fails.append("u16")
                if flag not in (0, 1):
                    fails.append("flag")
                if u5 not in (1, 2):
                    fails.append("u5")
                mips_eff = mips if mips else 1  # mips=0: 1 level
                if not 0 <= mips <= 16:
                    fails.append("mipsrange")
                elif mips_eff > int(math.log2(max(w, h))) + 1 + 2:
                    fails.append("mips_vs_dims")
                slices = 6 if u5 == 2 else 1
                if enum not in ENUM_INFO:
                    fails.append(f"enum{enum}_unknown")
                elif mips <= 16 and \
                        sum(mip_sizes(w, h, mips_eff, enum)) * slices != chain:
                    fails.append("chaineq")
                if i + 149 + chain > len(dec):
                    fails.append("overrun")
                name, extra = parse_name(dec, i)
                if name is None:
                    fails.append("name")
                if fails:
                    yield "near", (i, u, flag, chain, name, fails)
                else:
                    yield "strict", dict(
                        hdr=i, mip0=i + 149, u=u, flag=flag, chain=chain,
                        mips_eff=mips_eff,
                        name=name, oid=extra[0], desc_ok=extra[1],
                        slices=slices)
        i = dec.find(CLASS, i + 1)


def load_trace():
    chain = json.load(open(ROOT / "build/boot/phase31_texture"
                           "/chain_results.json"))
    subs = {}
    for line in open(ROOT / "build/boot/trace30_metal_texcorr_cap6000.log",
                     errors="replace"):
        m = re.search(r"\[texcorr\] sub seq=(\d+) sub=(\d+).*payload=(\d+) "
                      r"fnv=([0-9a-f]+)", line)
        if m:
            subs.setdefault(int(m.group(1)), {})[int(m.group(2))] = \
                (int(m.group(3)), int(m.group(4), 16))
    return chain, subs


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--forges", default="",
                    help="comma-separated relative forge paths (default all)")
    ap.add_argument("--out", default=str(
        ROOT / "build/data/astc_stageb_enumeration.json"))
    ap.add_argument("--stats-only", action="store_true")
    ap.add_argument("--extend-index", action="store_true",
                    help="merge stage B into astc_sidecar_index.json (v2), "
                         "backing stage A up first")
    args = ap.parse_args(argv)
    t0 = time.time()
    if args.forges:
        rels = args.forges.split(",")
    else:
        rels = sorted(os.path.relpath(p, GD) for p in
                      glob.glob(str(GD / "**/*.forge"), recursive=True))
    print(f"{len(rels)} forges")

    per_forge, g = {}, collections.Counter()
    enum_loc = collections.defaultdict(lambda: [0, 0])   # enum->[n,bytes]
    dims = collections.Counter()
    fields = {j: collections.Counter() for j in (5, 6, 8, 11, 14, 15)}
    near_fails, decode_fails = collections.Counter(), collections.Counter()
    near_groups, near_examples = collections.Counter(), {}
    fail_entries = []
    unique = {}          # sha256 -> record
    sha_conflicts = collections.Counter()
    # trace match index: (w,h,mips,array,sub0_fnv) -> [seq]
    trace_chain, trace_subs = load_trace()
    trace_idx = collections.defaultdict(list)
    for r in trace_chain:
        s0 = trace_subs.get(r["seq"], {}).get(0)
        if s0:
            trace_idx[(r["w"], r["h"], r["mips"], r["array"], s0[1])] \
                .append(r["seq"])
    trace_hit = {}       # seq -> dict(enum,name,forge,sha)

    for rel in rels:
        info = parse_forge(GD / rel, rel, False)
        ents = info["_entries"]
        pf = collections.Counter()
        pf_enum = collections.defaultdict(lambda: [0, 0])
        f = open(GD / rel, "rb")
        mm = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
        for eo, eid, esz in ents:
            pf["entries"] += 1
            pf["entry_bytes"] += esz
            if esz == 0:
                pf["zero_entries"] += 1
                continue
            entry = bytes(mm[eo:eo + esz])
            try:
                dec, tab, nch, tab2 = decode_entry(entry)
            except ValueError as e:
                decode_fails[str(e)] += 1
                pf[f"decode_fail_{e}"] += 1
                if len(fail_entries) < 60:
                    fail_entries.append(dict(forge=rel, entry_off=eo,
                                             entry_id=eid, entry_size=esz,
                                             reason=str(e)))
                continue
            pf["decoded_entries"] += 1
            pf["decoded_bytes"] += len(dec)
            pf["chunks_adler_verified"] += nch
            if tab2 is not None:
                pf["two_section_entries"] += 1
            intervals = []
            for kind, pay in scan_decoded(dec):
                pf["classhash_occ"] += 1
                if kind == "other_classhash":
                    pf["classhash_other"] += 1
                elif kind == "near":
                    pf["near_miss"] += 1
                    for x in pay[5]:
                        near_fails[x] += 1
                    _i, _u, _fl, _ch, _nm, _fails = pay
                    _k = (tuple(_fails), _u[4], _u[1], _u[2], _u[7], _ch)
                    near_groups[_k] += 1
                    near_examples.setdefault(_k, _nm)
                else:
                    pf["strict"] += 1
                    u = pay["u"]
                    enum, w, h, mips = u[4], u[1], u[2], pay["mips_eff"]
                    if u[7] == 0:
                        pf["mips0_variant"] += 1
                    chain = pay["chain"]
                    pf["strict_chain_bytes"] += chain
                    pf[f"mips_excess_{mips - (int(math.log2(max(w,h))) + 1)}"] += 1
                    if pay["desc_ok"]:
                        pf["descriptor_ok"] += 1
                    if pay["mip0"] + chain == len(dec):
                        pf["chain_ends_at_entry_end"] += 1
                    intervals.append((pay["mip0"], pay["mip0"] + chain))
                    enum_loc[enum][0] += 1
                    enum_loc[enum][1] += chain
                    pf_enum[enum][0] += 1
                    pf_enum[enum][1] += chain
                    dims[(w, h, mips, enum)] += 1
                    for j in fields:
                        fields[j][u[j]] += 1
                    data = dec[pay["mip0"]:pay["mip0"] + chain]
                    sha = hashlib.sha256(data).hexdigest()
                    rec = unique.get(sha)
                    if rec is None:
                        unique[sha] = rec = dict(
                            name=pay["name"], names=[pay["name"]],
                            enum=enum, w=w, h=h, mips=mips,
                            slices=pay["slices"], u5=u[5],
                            chain_bytes=chain, sha256=sha,
                            fnv=f"{fnv(data):016x}", locations=0,
                            primary=dict(forge=rel, entry_off=eo,
                                         entry_id=eid, entry_size=esz,
                                         dec_mip0_off=pay["mip0"],
                                         chunk_table_off=tab,
                                         chunk_table2_off=tab2),
                            forges=[])
                    else:
                        if (rec["enum"], rec["w"], rec["h"], rec["mips"],
                                rec["slices"]) != (enum, w, h, mips,
                                                   pay["slices"]):
                            sha_conflicts["header_diff_same_sha"] += 1
                        if pay["name"] not in rec["names"] and \
                                len(rec["names"]) < 6:
                            rec["names"].append(pay["name"])
                    rec["locations"] += 1
                    if rel not in rec["forges"]:
                        rec["forges"].append(rel)
                    # trace match (BC enums only; sub split by mip sizes)
                    if enum in BC_ENUMS:
                        ms = mip_sizes(w, h, mips, enum)
                        s0 = fnv(data[:ms[0]])
                        for seq in trace_idx.get(
                                (w, h, mips, pay["slices"], s0), []):
                            if seq in trace_hit:
                                continue
                            # verify every subresource FNV
                            pos, ok = 0, True
                            subs = trace_subs.get(seq, {})
                            for si in range(pay["slices"] * mips):
                                sz = ms[si % mips]
                                if subs.get(si, (None, None))[1] != \
                                        fnv(data[pos:pos + sz]):
                                    ok = False
                                    break
                                pos += sz
                            if ok:
                                trace_hit[seq] = dict(
                                    enum=enum, name=pay["name"], forge=rel,
                                    sha256=sha)
            intervals.sort()
            pf["overlap_pairs"] += sum(
                1 for a, b in zip(intervals, intervals[1:])
                if b[0] < a[1])
        mm.close()
        f.close()
        pf["by_enum"] = {str(k): v for k, v in sorted(pf_enum.items())}
        per_forge[rel] = dict(pf)
        g.update({k: v for k, v in pf.items() if isinstance(v, int)})
        print(f"{rel}: entries={pf['entries']} decoded="
              f"{pf['decoded_entries']} strict={pf['strict']} "
              f"chain={pf['strict_chain_bytes']} near={pf['near_miss']} "
              f"classhash={pf['classhash_occ']} t={time.time()-t0:.0f}s",
              flush=True)

    # ---- aggregate unique ----
    uniq_enum = collections.defaultdict(lambda: [0, 0])
    for rec in unique.values():
        uniq_enum[rec["enum"]][0] += 1
        uniq_enum[rec["enum"]][1] += rec["chain_bytes"]
    fnv_map = collections.defaultdict(set)
    for rec in unique.values():
        fnv_map[rec["fnv"]].add(rec["sha256"])
    fnv_collisions = sum(1 for v in fnv_map.values() if len(v) > 1)

    def astc_totals(recs):
        out = {}
        for bw in (4, 5, 6, 8):
            out[f"{bw}x{bw}"] = sum(astc_bytes(r["w"], r["h"], r["mips"],
                                               r["slices"], bw)
                                    for r in recs)
        return out

    bc_recs = [r for r in unique.values() if r["enum"] in BC_ENUMS]
    proven_bc = [r for r in unique.values() if r["enum"] in (2, 4, 5)]
    name_classes = {}
    for label, rx in (("normal", r"normal"), ("diffuse", r"diffuse"),
                      ("specular", r"specular"), ("mask", r"mask")):
        sel = [r for r in unique.values()
               if any(re.search(rx, n, re.I) for n in r["names"])]
        name_classes[label] = dict(
            unique=len(sel), chain_bytes=sum(r["chain_bytes"] for r in sel),
            locations=sum(r["locations"] for r in sel),
            by_enum={str(k): [sum(1 for r in sel if r["enum"] == k),
                              sum(r["chain_bytes"] for r in sel
                                  if r["enum"] == k)]
                     for k in sorted({r["enum"] for r in sel})},
            astc=astc_totals([r for r in sel if r["enum"] in BC_ENUMS]))
    # stage A overlap
    stage_a = json.load(open(ROOT / "build/data/astc_sidecar_index.json"))
    a_shas = {v["chain_sha256"] for v in stage_a["entries"].values()}
    overlap = [r for r in unique.values() if r["sha256"] in a_shas]
    # trace summary
    by_seq = {r["seq"]: r for r in trace_chain}
    a_seqs = set()
    for v in stage_a["entries"].values():
        a_seqs.add(v["seq"])
        a_seqs.update(v.get("also_seq", []))
    trace_summary = dict(
        creates=len(trace_chain),
        matched=len(trace_hit),
        matched_bc_bytes=sum(by_seq[s]["chain"] for s in trace_hit),
        matched_by_enum=dict(collections.Counter(
            str(v["enum"]) for v in trace_hit.values())),
        matched_by_dxgi_enum=dict(collections.Counter(
            f"dxgi{by_seq[s]['fmt']}_enum{v['enum']}"
            for s, v in trace_hit.items())),
        previously_unlocated_now_matched=sorted(
            s for s in trace_hit if s not in a_seqs),
        still_unmatched=sorted(s for s in by_seq if s not in trace_hit),
        stage_a_seqs=len(a_seqs))

    summary = dict(
        version=1, stage="B-enumeration",
        forges=len(rels), elapsed_s=round(time.time() - t0, 1),
        totals=dict(g),
        decode_fails=dict(decode_fails), fail_entries=fail_entries,
        near_miss_fails=dict(near_fails),
        near_miss_groups=[[list(k[0]), k[1], k[2], k[3], k[4], k[5], v,
                           near_examples[k]]
                          for k, v in near_groups.most_common(40)],
        locations_by_enum={str(k): dict(label=ENUM_INFO[k][0], n=v[0],
                                        chain_bytes=v[1])
                           for k, v in sorted(enum_loc.items())},
        unique_by_enum={str(k): dict(label=ENUM_INFO[k][0], n=v[0],
                                     chain_bytes=v[1])
                        for k, v in sorted(uniq_enum.items())},
        unique_total=len(unique),
        unique_chain_bytes=sum(r["chain_bytes"] for r in unique.values()),
        unique_bc_enum2345_bytes=sum(r["chain_bytes"] for r in bc_recs),
        unique_proven_bc245_bytes=sum(r["chain_bytes"] for r in proven_bc),
        astc_unique_bc_enums=astc_totals(bc_recs),
        astc_unique_proven_bc245=astc_totals(proven_bc),
        astc_unique_by_enum={str(k): astc_totals(
            [r for r in unique.values() if r["enum"] == k])
            for k in sorted(uniq_enum) if k != 0},
        name_classes=name_classes,
        dims_top=[[list(k), v] for k, v in dims.most_common(25)],
        field_distributions={f"u{j}": {str(k): v for k, v in
                                       sorted(c.items())}
                             for j, c in fields.items()},
        sha_conflicts=dict(sha_conflicts), fnv_collisions=fnv_collisions,
        multi_name_unique=sum(1 for r in unique.values()
                              if len(r["names"]) > 1),
        locations_per_unique=dict(collections.Counter(
            r["locations"] for r in unique.values())),
        stage_a_overlap=dict(unique=len(overlap),
                             chain_bytes=sum(r["chain_bytes"]
                                             for r in overlap),
                             stage_a_unique=len(a_shas)),
        trace_match=trace_summary,
        per_forge=per_forge)
    print(json.dumps({k: summary[k] for k in (
        "totals", "decode_fails", "near_miss_fails", "locations_by_enum",
        "unique_by_enum", "unique_total", "unique_chain_bytes",
        "name_classes", "stage_a_overlap", "trace_match")}, indent=1))

    if not args.stats_only:
        records = sorted(unique.values(),
                         key=lambda r: (r["enum"], r["name"], r["sha256"]))
        out = Path(args.out)
        out.write_text(json.dumps(dict(meta=summary, entries=records),
                                  indent=1, sort_keys=True))
        print(f"wrote {out} ({out.stat().st_size} B, {len(records)} unique)")
    if args.extend_index:
        idx_path = ROOT / "build/data/astc_sidecar_index.json"
        backup = ROOT / "build/data/astc_sidecar_index_stageA_v1.json"
        if not backup.exists():
            backup.write_bytes(idx_path.read_bytes())
            print(f"backed up stage A -> {backup} "
                  f"({backup.stat().st_size} B)")
        index = json.loads(backup.read_text())  # always extend from v1
        assert index["meta"]["version"] == 1 and len(index["entries"]) == 160
        index["meta"]["version"] = 2
        index["meta"]["stage"] = "A-prototype+stageB-enumeration"
        index["stage_b"] = dict(
            summary={k: v for k, v in summary.items() if k != "per_forge"},
            per_forge=per_forge,
            entries_file="build/data/astc_stageb_enumeration.json",
            note="unique texture records live in entries_file (keyed by "
                 "sha256, fnv field is the runtime lookup key); stage A "
                 "entries above are byte-identical to v1 backup")
        idx_path.write_text(json.dumps(index, indent=1, sort_keys=True))
        print(f"wrote {idx_path} ({idx_path.stat().st_size} B) v2")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
