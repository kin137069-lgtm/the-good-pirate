#!/usr/bin/env python3
"""AC4 forge + texture census (phase 28, read-only).

What is PROVABLE here, and how it was established (2026-12-17, from the
files themselves, no external format doc in this repo):

Forge container (all 38 .forge files share an identical 1050-byte prefix):
  offset 0     "scimitar" magic; bytes 8..1049 identical in every forge
               (mostly zero; semantics of the few nonzero header bytes
               at 8..29 are NOT established and are not guessed here)
  offset 1050  u32 total entry count N
  offset 1082  u32 index-block count = ceil(N/5000)
  offset 1086  u32 first index-struct offset (=1094)
  offset 1090  u32 entries in first block = min(N,5000)
  index struct (48 bytes, u32 fields):
               [count, ?, table_offset, 0, next_struct_offset u64
                (0xFFFF... = none; first block always -1),
                range_lo, range_hi, table_offset+100000, 0,
                table_offset+1060000, 0]
               First struct at 1094, table at 1142. Later structs are
               NOT pointed to by the first; they sit immediately after
               a data blob of the previous block (found by testing
               every entry-end offset against the struct signature:
               table_offset == struct+48, +100000/+1060000 fields,
               range_lo a multiple of 5000) and then chain via the
               next-offset field (e.g. CaribbeanSea block2 -> block3).
  index table  count * 20-byte entries {u64 offset, u64 id, u32 size},
               capacity 5000 entries (100000 bytes) per block, followed
               by 960000 + 880001 reserved bytes (GlobalMetaFile slot
               at table+100000, _Lost&Found slot at table+1060000 in
               block 1) before that block's data region. Entries are
               not sorted by offset or id; size-0 entries are
               placeholders for replaced files; gaps between blobs are
               dead space from in-place updates. Blob bytes are
               Scimitar serialized packages (dependency list + object
               graph), NOT raw textures: head u32 = 4+11*k with
               k = u16 at +6 dependencies (12 bytes each from +8),
               then a recurring 8-byte GUID 33 aa fb 57 99 fa 04 10.
               Which objects inside a package are textures, and their
               dimensions/format/mip layout, is NOT established by
               this tool -- that is the blocker for a true per-texture
               forge census (see src/metal/ASTC_PIPELINE.md).

Texture census therefore comes from the D3D11 trace (CreateTexture2D
descs actually created in the cap-6000 scene run), with exact BC byte
counts for those descs and ASTC byte counts per block-size scenario.
Forge-scale ASTC totals are ESTIMATES: they apply the trace ASTC/BC
ratio to an assumed texture share of forge entry bytes, because the
texture share inside packages is not yet provable.

Read-only: never writes to game/. Optional --json writes only there.
"""
import argparse, collections, glob, json, mmap, os, re, struct, sys

BLOCK_CAP = 5000
ENTRY = struct.Struct("<QQI")          # offset, id, size
RESERVED_AFTER_TABLE = 960000 + 880001  # meta slots before data region
GUID = bytes.fromhex("33aafb5799fa0410")

DXGI = {10: ("RGBA16_FLOAT", 8), 28: ("RGBA8_UNORM", 4),
        29: ("RGBA8_UNORM_SRGB", 4), 31: ("RGBA8_SNORM", 4),
        34: ("RG16_FLOAT", 4), 35: ("RG16_UNORM", 4),
        40: ("D32_FLOAT", 4), 41: ("R32_FLOAT", 4),
        44: ("R24G8_TYPELESS", 4), 45: ("D24_UNORM_S8_UINT", 4),
        49: ("RG8_UNORM", 2), 54: ("R16_FLOAT", 2),
        56: ("R16_UNORM", 2), 61: ("R8_UNORM", 1),
        62: ("R8_UINT", 1), 63: ("R8_SNORM", 1), 65: ("A8_UNORM", 1),
        71: ("BC1_UNORM", 0), 72: ("BC1_UNORM_SRGB", 0),
        74: ("BC2_UNORM", 0), 75: ("BC2_UNORM_SRGB", 0),
        77: ("BC3_UNORM", 0), 78: ("BC3_UNORM_SRGB", 0),
        80: ("BC4_UNORM", 0), 83: ("BC5_UNORM", 0),
        87: ("BGRA8_UNORM", 4), 88: ("BGRA8_UNORM_SRGB*", 4),
        95: ("BC6H_UF16", 0), 98: ("BC7_UNORM", 0),
        99: ("BC7_UNORM_SRGB", 0)}
BC_BLOCK_BYTES = {71: 8, 72: 8, 74: 16, 75: 16, 77: 16, 78: 16,
                  80: 8, 83: 16, 95: 16, 98: 16, 99: 16}


def ceil_div(a, b):
    return -(-a // b)


def mip_levels(w, h, mips):
    if mips:
        return mips
    return max(w, h).bit_length()  # D3D11 mips=0: full chain to 1x1


def bc_bytes(w, h, mips, array, fmt):
    total = 0
    for i in range(mip_levels(w, h, mips)):
        total += ceil_div(max(w >> i, 1), 4) * ceil_div(max(h >> i, 1), 4) \
            * BC_BLOCK_BYTES[fmt]
    return total * array


def astc_bytes(w, h, mips, array, bw, bh):
    total = 0
    for i in range(mip_levels(w, h, mips)):
        total += ceil_div(max(w >> i, 1), bw) * ceil_div(max(h >> i, 1), bh) * 16
    return total * array


def parse_block_struct(mm, off):
    if off + 48 > len(mm):
        return None
    u = struct.unpack_from("<12I", mm, off)
    nxt = struct.unpack_from("<Q", mm, off + 16)[0]
    return {"struct_off": off, "count": u[0], "field1": u[1],
            "table_off": u[2], "next_off": None if nxt == 0xFFFFFFFFFFFFFFFF else nxt,
            "range_lo": u[6], "range_hi": u[7],
            "slot1_off": u[8], "slot2_off": u[10]}


def is_block_struct(mm, off):
    """Signature test for a later index block at candidate offset."""
    s = parse_block_struct(mm, off)
    if not s:
        return None
    if not (1 <= s["count"] <= BLOCK_CAP):
        return None
    if s["table_off"] != off + 48:
        return None
    if s["slot1_off"] != s["table_off"] + 100000:
        return None
    if s["slot2_off"] != s["table_off"] + 1060000:
        return None
    if s["range_lo"] == 0 or s["range_lo"] % BLOCK_CAP:
        return None
    if s["range_hi"] != s["range_lo"] + BLOCK_CAP - 1:
        return None
    return s


def parse_forge(path, rel, read_heads):
    size = os.path.getsize(path)
    with open(path, "rb") as f:
        mm = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
        try:
            magic = bytes(mm[:8])
            total = struct.unpack_from("<I", mm, 1050)[0]
            block_count = struct.unpack_from("<I", mm, 1082)[0]
            first_struct = struct.unpack_from("<I", mm, 1086)[0]
            blocks, entries = [], []
            pending = [first_struct]
            seen_structs = set()
            while pending and len(entries) < total:
                soff = pending.pop(0)
                if soff in seen_structs:
                    continue
                seen_structs.add(soff)
                s = parse_block_struct(mm, soff)
                if s is None:
                    break
                n = min(s["count"], BLOCK_CAP)
                bent = [ENTRY.unpack_from(mm, s["table_off"] + 20 * i)
                        for i in range(n)]
                s["entries_parsed"] = n
                blocks.append(s)
                entries.extend(bent)
                if s["next_off"] is not None:
                    pending.append(s["next_off"])
                elif len(entries) < total:
                    # Next block sits right after some blob of this block.
                    for cand in sorted({o + z for o, _i, z in bent if z}):
                        if cand not in seen_structs and is_block_struct(mm, cand):
                            pending.append(cand)
                            break
            # Coverage: union of [0, first data) + per-block reserved
            # regions + entry blobs; remainder = dead/unaccounted.
            spans = [(0, blocks[0]["table_off"] + 100000 + RESERVED_AFTER_TABLE)] \
                if blocks else []
            for s in blocks[1:]:
                spans.append((s["struct_off"],
                              s["table_off"] + 100000 + RESERVED_AFTER_TABLE))
            spans += [(o, o + z) for o, _i, z in entries if z]
            spans = sorted((a, min(b, size)) for a, b in spans if a < size)
            covered, cur_a, cur_b = 0, None, None
            for a, b in spans:
                if cur_a is None:
                    cur_a, cur_b = a, b
                elif a <= cur_b:
                    cur_b = max(cur_b, b)
                else:
                    covered += cur_b - cur_a
                    cur_a, cur_b = a, b
            if cur_a is not None:
                covered += cur_b - cur_a
            by_off = sorted(entries)
            overlaps = sum(1 for i in range(len(by_off) - 1)
                           if by_off[i][2] and
                           by_off[i][0] + by_off[i][2] > by_off[i + 1][0])
            heads = collections.Counter()
            dep_counts = collections.Counter()
            guid_hits = 0
            if read_heads:
                for o, _i, z in entries:
                    if not z or o + 8 > size:
                        heads["empty"] += 1
                        continue
                    v = struct.unpack_from("<I", mm, o)[0]
                    k = struct.unpack_from("<H", mm, o + 6)[0]
                    if v == 4 + 11 * k and o + 8 + 12 * k + 8 <= o + z:
                        heads["package_dep_list"] += 1
                        dep_counts[k] += 1
                        if bytes(mm[o + 8 + 12 * k:o + 16 + 12 * k]) == GUID:
                            guid_hits += 1
                    else:
                        heads[f"other_head_{v}"] += 1
            return {
                "path": rel, "size": size, "magic_ok": magic == b"scimitar",
                "entries_declared": total, "blocks_declared": block_count,
                "blocks_found": len(blocks),
                "block_ranges": [[s["range_lo"], s["range_hi"], s["count"]]
                                 for s in blocks],
                "entries_parsed": len(entries),
                "entry_bytes": sum(z for _o, _i, z in entries),
                "zero_size_entries": sum(1 for _o, _i, z in entries if not z),
                "duplicate_ids": len(entries) - len({i for _o, i, _z in entries}),
                "overlaps": overlaps,
                "out_of_bounds": sum(1 for o, _i, z in entries
                                     if o + z > size),
                "covered_bytes": covered,
                "dead_or_unaccounted_bytes": size - covered,
                "largest_entry": max((z for _o, _i, z in entries), default=0),
                "id_high32_top": collections.Counter(
                    i >> 32 for _o, i, _z in entries).most_common(5),
                "heads": dict(heads), "dep_count_top": dep_counts.most_common(8),
                "guid_after_deps": guid_hits,
                "_entries": entries,
            }
        finally:
            mm.close()


def trace_census(path):
    tex = []
    pat = re.compile(r"tex2d desc (\d+)x(\d+) mips=(\d+) array=(\d+) "
                     r"fmt=(\d+) samples=(\d+) usage=(\d+) bind=0x([0-9a-f]+)")
    with open(path, errors="ignore") as f:
        for line in f:
            m = pat.search(line)
            if m:
                w, h, mips, arr, fmt, samples, usage = map(int, m.groups()[:7])
                tex.append(dict(w=w, h=h, mips=mips, array=arr, fmt=fmt,
                                samples=samples, usage=usage,
                                bind=int(m.group(8), 16)))
    by_fmt = {}
    for t in tex:
        name, bpp = DXGI.get(t["fmt"], (f"fmt{t['fmt']}", 0))
        e = by_fmt.setdefault(t["fmt"], dict(name=name, count=0, bytes=0,
                                             mips1=0, astc_6x6=0, astc_4x4=0,
                                             astc_8x8=0,
                                             dims=collections.Counter()))
        if t["fmt"] in BC_BLOCK_BYTES:
            for lbl, bw in (("astc_6x6", 6), ("astc_4x4", 4), ("astc_8x8", 8)):
                e[lbl] += astc_bytes(t["w"], t["h"], t["mips"], t["array"], bw, bw)
        e["count"] += 1
        e["dims"][f"{t['w']}x{t['h']}"] += 1
        if t["mips"] == 1:
            e["mips1"] += 1
        if t["fmt"] in BC_BLOCK_BYTES:
            e["bytes"] += bc_bytes(t["w"], t["h"], t["mips"], t["array"], t["fmt"])
        else:
            lvl = sum(max(t["w"] >> i, 1) * max(t["h"] >> i, 1)
                      for i in range(mip_levels(t["w"], t["h"], t["mips"])))
            e["bytes"] += lvl * bpp * t["array"] * t["samples"]
    bc = [t for t in tex if t["fmt"] in BC_BLOCK_BYTES]
    scenarios = {}
    def scen(label, pick):
        scenarios[label] = sum(
            astc_bytes(t["w"], t["h"], t["mips"], t["array"], *pick(t))
            for t in bc)
    scen("all_bc_astc_6x6", lambda t: (6, 6))
    scen("all_bc_astc_4x4", lambda t: (4, 4))
    scen("current_metal_format_rule_bc_6x6_bc7_4x4",
         lambda t: (4, 4) if t["fmt"] in (98, 99) else (6, 6))
    scen("bc1_6x6_bc2_bc3_4x4_ui_normal_proxy",
         lambda t: (6, 6) if t["fmt"] in (71, 72) else (4, 4))
    scen("bc1_8x8_bc2_bc3_4x4", lambda t: (8, 8) if t["fmt"] in (71, 72) else (4, 4))
    return {
        "trace": path, "tex2d_creates": len(tex),
        "by_fmt": {str(k): dict(v, dims=v["dims"].most_common(6))
                   for k, v in sorted(by_fmt.items())},
        "bc_creates": len(bc),
        "bc_bytes_exact_for_descs": sum(
            bc_bytes(t["w"], t["h"], t["mips"], t["array"], t["fmt"]) for t in bc),
        "astc_scenarios_bytes": scenarios,
        "bc_dims_top": collections.Counter(
            f"{t['w']}x{t['h']}" for t in bc).most_common(10),
        "bc_mips": dict(sorted(collections.Counter(t["mips"] for t in bc).items())),
    }


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--game-dir", default=os.path.join(
        here, "..", "game", "Assassin's Creed IV Black Flag"))
    ap.add_argument("--trace", default=os.path.join(
        here, "..", "build", "boot", "trace27_metal_cap6000.log"))
    ap.add_argument("--no-heads", action="store_true",
                    help="skip per-package head classification (faster)")
    ap.add_argument("--json", help="also write full census JSON here")
    a = ap.parse_args()

    forges = sorted(glob.glob(os.path.join(a.game_dir, "**", "*.forge"),
                              recursive=True))
    if not forges:
        sys.exit(f"no .forge files under {a.game_dir}")
    results, all_ids = [], collections.Counter()
    for p in forges:
        r = parse_forge(p, os.path.relpath(p, a.game_dir), not a.no_heads)
        all_ids.update(i for _o, i, _z in r.pop("_entries"))
        results.append(r)
        print(f"{r['path']:52} size={r['size']:11} entries="
              f"{r['entries_parsed']}/{r['entries_declared']} blocks="
              f"{r['blocks_found']}/{r['blocks_declared']} entry_bytes="
              f"{r['entry_bytes']:11} dead={r['dead_or_unaccounted_bytes']:10} "
              f"zero={r['zero_size_entries']} dup={r['duplicate_ids']} "
              f"oob={r['out_of_bounds']} overlap={r['overlaps']}")

    tot = {k: sum(r[k] for r in results) for k in
           ("size", "entries_declared", "entries_parsed", "entry_bytes",
            "zero_size_entries", "dead_or_unaccounted_bytes", "covered_bytes")}
    heads = collections.Counter()
    for r in results:
        heads.update(r["heads"])
    print(f"\nFORGE TOTAL files={len(results)} size={tot['size']} "
          f"({tot['size']/1e9:.3f} GB) entries={tot['entries_parsed']}/"
          f"{tot['entries_declared']} entry_bytes={tot['entry_bytes']} "
          f"dead_or_unaccounted={tot['dead_or_unaccounted_bytes']} "
          f"zero_size={tot['zero_size_entries']}")
    other = sum(c for k, c in heads.items()
                if k not in ("package_dep_list", "empty", "other_head_1"))
    print(f"package heads: dep_list={heads.get('package_dep_list', 0)} "
          f"head_1_id16={heads.get('other_head_1', 0)} "
          f"empty={heads.get('empty', 0)} other={other} "
          f"other_top={[(k, c) for k, c in heads.most_common(12) if k.startswith('other_head_') and k != 'other_head_1'][:6]} "
          f"guid_after_deps={sum(r['guid_after_deps'] for r in results)}")
    print(f"reserved_header_index_bytes="
          f"{tot['size'] - tot['entry_bytes'] - tot['dead_or_unaccounted_bytes']} "
          f"blocks_total={sum(r['blocks_found'] for r in results)}")
    print(f"ids: distinct={len(all_ids)} appearing_in_multiple_forges="
          f"{sum(1 for c in all_ids.values() if c > 1)} "
          f"max_forges_per_id={max(all_ids.values())}")

    nonforge = collections.Counter()
    for dp, _dn, fn in os.walk(a.game_dir):
        for fn_ in fn:
            if not fn_.endswith(".forge"):
                nonforge[os.path.splitext(fn_)[1].lower() or "(none)"] += \
                    os.path.getsize(os.path.join(dp, fn_))
    print(f"non-forge game bytes={sum(nonforge.values())} "
          f"by_ext={nonforge.most_common(8)}")

    tr = trace_census(a.trace)
    print(f"\nTRACE {os.path.basename(a.trace)} tex2d_creates="
          f"{tr['tex2d_creates']} bc_creates={tr['bc_creates']} "
          f"bc_bytes_exact={tr['bc_bytes_exact_for_descs']}")
    for fmt, e in tr["by_fmt"].items():
        print(f"  fmt={fmt:>3} {e['name']:22} n={e['count']:4} "
              f"mips1={e['mips1']:4} bytes={e['bytes']:10} dims={e['dims'][:4]}")
    print(f"  bc_mips={tr['bc_mips']} bc_dims_top={tr['bc_dims_top']}")
    for label, b in tr["astc_scenarios_bytes"].items():
        print(f"  ASTC scenario {label}: {b} bytes "
              f"(ratio vs BC {b/tr['bc_bytes_exact_for_descs']:.4f})")
    for fmt, e in tr["by_fmt"].items():
        if int(fmt) in BC_BLOCK_BYTES:
            print(f"  per-fmt {e['name']}: BC={e['bytes']} "
                  f"ASTC6x6={e['astc_6x6']} ASTC4x4={e['astc_4x4']} "
                  f"ASTC8x8={e['astc_8x8']}")

    # ESTIMATE ONLY: texture share of forge entry bytes is not provable
    # until package object graphs are parsed. Show the arithmetic.
    print("\nESTIMATE (not measured): installed forge bytes if textures are "
          "S% of entry bytes and transcode at the trace ASTC/BC ratio; "
          "dead/reserved space assumed reclaimed by repacking:")
    for label, b in tr["astc_scenarios_bytes"].items():
        ratio = b / tr["bc_bytes_exact_for_descs"]
        row = []
        for share in (0.3, 0.5, 0.7):
            est = tot["entry_bytes"] * (1 - share + share * ratio)
            row.append(f"S={int(share*100)}%:{est/1e9:.2f}GB")
        print(f"  {label:48} " + " ".join(row))

    if a.json:
        with open(a.json, "w") as f:
            json.dump(dict(forges=results, totals=tot, heads=dict(heads),
                           nonforge_by_ext=dict(nonforge), trace=tr),
                      f, indent=1, default=str)
        print(f"\nwrote {a.json}")


if __name__ == "__main__":
    main()
