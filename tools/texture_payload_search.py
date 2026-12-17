#!/usr/bin/env python3
"""Phase 29/30: locate BC texture payloads inside forge entries by content.

Parses [texcorr] create lines (head 16B + tight-payload FNV-1a-64) from
a harness trace, searches the head bytes in the forges that were read
before each create, and confirms a hit only if the FNV over the tight
payload bytes at that offset matches. A confirmed hit pins the payload
forge offset; entry mapping (forge_texture_census.parse_forge) then
gives entry id + offset-in-entry, the first layout fact. Read-only.
"""
import argparse, json, re, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).parent))
from forge_texture_census import parse_forge

CREATE = re.compile(
    r"\[texcorr\] create seq=(\d+) tid=(\d+) ret=0x([0-9a-f]+) (\d+)x(\d+) "
    r"mips=(\d+) array=(\d+) fmt=(\d+) usage=(\d+) init=0x([0-9a-f]+) "
    r"sub0_sysmem=0x([0-9a-f]+) sub0_pitch=(\d+) sub0_slice=(\d+) "
    r"payload=(\d+) fnv=([0-9a-f]+) head=([0-9a-f]*) pitch_bad=(\d+)")
SUB = re.compile(
    r"\[texcorr\] sub seq=(\d+) sub=(\d+) mip=(\d+) slice=(\d+) "
    r"sysmem=0x([0-9a-f]+) pitch=(\d+) row=(\d+) rows=(\d+) "
    r"payload=(\d+) fnv=([0-9a-f]+) head=([0-9a-f]*)")
READ = re.compile(r"\[texcorr\] read .* file=(\S+\.forge) ")
BC = {71,72,74,75,77,78,80,81,83,84,95,96,98,99}

def _fnv64_py(data):
    h = 1469598103934665603
    for b in data:
        h ^= b; h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return h

# Phase 30: C-accelerated FNV (python loop over MB payloads x many head
# hits was minutes); falls back to python if cc unavailable.
try:
    import ctypes, subprocess, tempfile, os
    _src = ('#include <stdint.h>\n#include <stddef.h>\n'
            'uint64_t ac4_fnv64(const unsigned char*p,size_t n){'
            'uint64_t h=1469598103934665603ull;'
            'for(size_t i=0;i<n;i++){h^=p[i];h*=1099511628211ull;}'
            'return h;}')
    _d = tempfile.mkdtemp(prefix='ac4fnv')
    open(os.path.join(_d, 'f.c'), 'w').write(_src)
    subprocess.run(['cc', '-O2', '-shared', '-fPIC',
                    os.path.join(_d, 'f.c'), '-o', os.path.join(_d, 'f.so')],
                   check=True, capture_output=True)
    _lib = ctypes.CDLL(os.path.join(_d, 'f.so'))
    _lib.ac4_fnv64.restype = ctypes.c_uint64
    _lib.ac4_fnv64.argtypes = [ctypes.c_char_p, ctypes.c_size_t]
    def fnv64(data):
        return _lib.ac4_fnv64(bytes(data), len(data))
except Exception:
    fnv64 = _fnv64_py

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("log")
    ap.add_argument("--game-dir", default="game/Assassin's Creed IV Black Flag")
    ap.add_argument("--max-candidates", type=int, default=200,
        help="cap head-hit FNV checks per create (common BC heads "
             "occur millions of times); overflow counted, not hidden")
    ap.add_argument("--min-mips", type=int, default=1)
    ap.add_argument("--limit", type=int, default=0, help="max BC creates")
    ap.add_argument("--json", default="")
    ap.add_argument("--sub", type=int, default=-1,
        help="search this subresource payload instead of whole chain "
             "(0=mip0: pins mip-split vs interleaved layout)")
    ap.add_argument("--head-only", action="store_true",
        help="confirm 16B head hit only (payload may be mip-split)")
    a = ap.parse_args()
    creates, seen_forges, subs = [], [], {}
    for line in open(a.log, errors="replace"):
        m = READ.search(line)
        if m and m.group(1) not in seen_forges:
            seen_forges.append(m.group(1))
        m = SUB.search(line)
        if m:
            g = m.groups()
            subs.setdefault(int(g[0]), {})[int(g[1])] = dict(
                mip=int(g[2]), payload=int(g[8]),
                fnv=int(g[9], 16), head=g[10])
        m = CREATE.search(line)
        if m:
            g = m.groups()
            creates.append(dict(seq=int(g[0]), w=int(g[3]), h=int(g[4]),
                mips=int(g[5]), array=int(g[6]), fmt=int(g[7]),
                payload=int(g[13]), fnv=int(g[14], 16), head=g[15],
                forges=list(seen_forges)))
    if a.sub >= 0:
        kept = []
        for c in creates:
            rec = subs.get(c["seq"], {}).get(a.sub)
            if rec:
                c = dict(c, payload=rec["payload"], fnv=rec["fnv"],
                         head=rec["head"], sub=a.sub)
                kept.append(c)
        print(f"sub={a.sub} creates_with_sub={len(kept)}/{len(creates)}")
        creates = kept
    bc = [c for c in creates if c["mips"] >= a.min_mips and c["fmt"] in BC and c["payload"] > 0
          and len(c["head"]) == 32
          and len(set(bytes.fromhex(c["head"]))) > 3]  # skip defaults
    if a.limit: bc = bc[:a.limit]
    print(f"creates={len(creates)} bc_searchable={len(bc)} "
          f"forges_read={seen_forges}")
    cache = {}
    def forge_bytes(name):
        # mmap: forges are GBs; read_bytes x several thrashes RAM
        if name not in cache:
            import mmap
            p = Path(a.game_dir) / name
            if p.exists() and p.stat().st_size:
                f = open(p, 'rb')
                cache[name] = mmap.mmap(f.fileno(), 0,
                                        access=mmap.ACCESS_READ)
            else:
                cache[name] = b""
        return cache[name]
    entries = {}
    def entry_at(name, off):
        if name not in entries:
            try: entries[name] = parse_forge(Path(a.game_dir) / name, name, False)["_entries"]
            except Exception as e: entries[name] = []
        for e in entries[name]:
            eo, eid, esz = e[0], e[1], e[2]
            if eo <= off < eo + esz:
                return eid, eo, esz, off - eo
        return None
    results = []
    for c in bc:
        head = bytes.fromhex(c["head"])
        hits = []
        cand = 0
        for name in c["forges"]:
            data = forge_bytes(name)
            start = 0
            while True:
                i = data.find(head, start)
                if i < 0: break
                start = i + 1
                cand += 1
                if cand > a.max_candidates: break
                if a.head_only or (i + c["payload"] <= len(data) and
                        fnv64(data[i:i+c["payload"]]) == c["fnv"]):
                    hits.append((name, i))
                    if len(hits) >= 4: break
            if len(hits) >= 4 or cand > a.max_candidates: break
        rec = dict(c, candidates=cand,
                   cand_overflow=cand > a.max_candidates, hits=[dict(forge=n, off=o,
                    entry=entry_at(n, o)) for n, o in hits])
        results.append(rec)
    confirmed = [r for r in results if r["hits"]]
    multi = [r for r in results if len(r["hits"]) > 1]
    print(f"confirmed_payload_hits={len(confirmed)}/{len(bc)} "
          f"multi_hit={len(multi)} "
          f"cand_overflow={sum(1 for r in results if r['cand_overflow'])}")
    by_forge = {}
    for r in confirmed:
        for hit in r["hits"]:
            by_forge[hit["forge"]] = by_forge.get(hit["forge"], 0) + 1
    print(f"hits_by_forge={by_forge}")
    for r in confirmed[:12]:
        hit = r["hits"][0]
        print(f"seq={r['seq']} {r['w']}x{r['h']} mips={r['mips']} "
              f"fmt={r['fmt']} payload={r['payload']} -> {hit['forge']} "
              f"off=0x{hit['off']:x} entry={hit['entry']}")
    if a.json:
        Path(a.json).write_text(json.dumps(results, default=str))
        print(f"wrote {a.json}")
    print("VERDICT: " + ("payload location pinned by content for "
          f"{len(confirmed)} BC creates; layout fields around payload "
          "still to reverse." if confirmed else
          "no content-confirmed payload hits; layout NOT proven."))

if __name__ == "__main__":
    main()
