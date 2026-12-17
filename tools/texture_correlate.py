#!/usr/bin/env python3
"""Correlate forge reads with BC CreateTexture2D calls in a trace log.

Phase 29 prototype for the ASTC blocker (src/metal/ASTC_PIPELINE.md S2):
textures live inside serialized forge packages; the layout is unproven.
This tool tests how far EXISTING logs get us, and parses the proposed
[ texcorr ] lines (see below) when a future run provides them.

What existing logs contain (verified 2026-12-17, trace24_prof2.log =
non-quiet, trace27_metal_cap6000.log = AC4_D3D_QUIET):
  * kernel32 overlapped reads, always logged:
      AC4 overlapped complete ov=0x.. bytes=N err=E hEvent=0x..
          file=<rel> off=0x..
    Fixed streaming chunks (256 KiB / 32 KiB), sequential per forge.
    NO destination buffer VA, NO requested count, NO tid/seq, and the
    same line is emitted for overlapped WriteFile. Sync ReadFile and
    ReadFileEx log NOTHING (only aggregate bytes_read on close).
  * d3d11trace, always logged:  [d3d] tex2d desc WxH mips= array=
    fmt= samples= usage= bind= cpu= misc=
    The generic call line (suppressed by AC4_D3D_QUIET) additionally
    carries args=<desc> <pInitialData array> <ppTexture>: the array VA
    only, never dereferenced (no pSysMem/pitch/hash/bytes). In
    trace24_prof2 every BC create is usage=1 (IMMUTABLE) with a
    non-NULL initial-data array and there are zero UpdateSubresource
    calls, so initial data is the sole BC upload path -- but its
    contents are not in any existing log, and
    metal_forward_create() forwards NULL/0/0 for textures
    (d3d11trace.c method 5), unlike CreateBuffer which forwards init.

So existing logs support only TEMPORAL + RANGE correlation: map each
read range onto forge index entries (forge_texture_census.parse_forge,
index only), then for each BC create list entries touched by the last
K reads, their cumulative read coverage, whether they completed inside
the window, and whether entry size can hold the BC payload. That
yields candidates, never proof: reads are big sequential chunks that
span many entries (or sit inside one multi-megabyte package), BC
creates arrive in bursts with zero reads between most of them, and
there is no buffer/content link between a read and a create.

Proposed [texcorr] lines (env AC4_TRACE_TEXCORR=1, off by default;
spec in the phase-29 report) add exactly the missing links:
  [texcorr] read   seq= tid= h= file= off= req= bytes= buf= fnv= head=
  [texcorr] create seq= tid= ret= WxH mips= array= fmt= usage=
                   init= sub0_sysmem= sub0_pitch= sub0_slice=
                   payload= fnv= head=
With buf= + sub0_sysmem= this tool also checks exact containment
(pSysMem inside a read buffer => forge offset of the payload), and
head=/fnv= allow searching candidate package bytes for the payload.
Neither check can fire on existing logs; both report 0 there, which
is the point: layout is NOT proven by existing logs.

Read-only. --json writes only where told.
"""
import argparse, bisect, collections, json, os, re, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import forge_texture_census as fc

BC_FMT = fc.BC_BLOCK_BYTES  # dxgi fmt -> block bytes

RE_OV = re.compile(r"overlapped complete ov=0x([0-9a-f]+) bytes=(\d+) "
                   r"err=(\d+) hEvent=0x([0-9a-f]+) file=(\S+) off=0x([0-9a-f]+)")
RE_CALL = re.compile(r"ID3D11Device::CreateTexture2D this=0x[0-9a-f]+ "
                     r"args=([0-9a-f]+) ([0-9a-f]+) ([0-9a-f]+)")
RE_DESC = re.compile(r"tex2d desc (\d+)x(\d+) mips=(\d+) array=(\d+) fmt=(\d+) "
                     r"samples=(\d+) usage=(\d+) bind=0x([0-9a-f]+) "
                     r"cpu=0x([0-9a-f]+) misc=0x([0-9a-f]+)")
RE_TC_READ = re.compile(r"\[texcorr\] read seq=(\d+) tid=(\d+) h=0x([0-9a-f]+) "
                        r"file=(\S+) off=0x([0-9a-f]+) req=(\d+) bytes=(\d+) "
                        r"buf=0x([0-9a-f]+) fnv=([0-9a-f]+) head=([0-9a-f]*)")
RE_TC_CREATE = re.compile(
    r"\[texcorr\] create seq=(\d+) tid=(\d+) ret=0x([0-9a-f]+) "
    r"(\d+)x(\d+) mips=(\d+) array=(\d+) fmt=(\d+) usage=(\d+) "
    r"init=0x([0-9a-f]+) sub0_sysmem=0x([0-9a-f]+) sub0_pitch=(\d+) "
    r"sub0_slice=(\d+) payload=(\d+) fnv=([0-9a-f]+) head=([0-9a-f]*)")
RE_OPEN = re.compile(r"AC4 file open (\S+) access=0x([0-9a-f]+) disp=(\d+) h=0x([0-9a-f]+)")
RE_CLOSE = re.compile(r"AC4 file close (\S+) bytes_read=(\d+)")


def parse_log(path):
    reads, creates, opens, closes = [], [], [], []
    pending_call = None
    with open(path, errors="ignore") as f:
        for ln, line in enumerate(f):
            m = RE_OV.search(line)
            if m:
                reads.append(dict(line=ln, kind="overlapped",
                                  ov=int(m.group(1), 16), bytes=int(m.group(2)),
                                  err=int(m.group(3)), file=m.group(5),
                                  off=int(m.group(6), 16), buf=None, tid=None))
                continue
            m = RE_TC_READ.search(line)
            if m:
                reads.append(dict(line=ln, kind="texcorr",
                                  seq=int(m.group(1)), tid=int(m.group(2)),
                                  file=m.group(4), off=int(m.group(5), 16),
                                  req=int(m.group(6)), bytes=int(m.group(7)),
                                  buf=int(m.group(8), 16), fnv=m.group(9),
                                  head=m.group(10)))
                continue
            m = RE_CALL.search(line)
            if m:
                pending_call = (ln, m.groups())
                continue
            m = RE_DESC.search(line)
            if m:
                w, h, mips, arr, fmt, samples, usage = map(int, m.groups()[:7])
                init = None
                if pending_call and ln - pending_call[0] <= 3:
                    init = int(pending_call[1][1], 16)
                pending_call = None
                creates.append(dict(line=ln, w=w, h=h, mips=mips, array=arr,
                                    fmt=fmt, samples=samples, usage=usage,
                                    bind=int(m.group(8), 16),
                                    cpu=int(m.group(9), 16), init=init,
                                    sysmem=None, fnv=None, head=None,
                                    payload=(fc.bc_bytes(w, h, mips, arr, fmt)
                                             if fmt in BC_FMT else None)))
                continue
            m = RE_TC_CREATE.search(line)
            if m:
                # texcorr create supplements the desc line for same create:
                # attach to the most recent create without sysmem.
                for c in reversed(creates):
                    if c["sysmem"] is None and ln - c["line"] <= 5:
                        c["sysmem"] = int(m.group(11), 16)
                        c["sub0_pitch"] = int(m.group(12))
                        c["fnv"], c["head"] = m.group(15), m.group(16)
                        c["tid"] = int(m.group(2))
                        break
                continue
            m = RE_OPEN.search(line)
            if m:
                opens.append(dict(line=ln, file=m.group(1),
                                  handle=int(m.group(4), 16)))
                continue
            m = RE_CLOSE.search(line)
            if m:
                closes.append(dict(line=ln, file=m.group(1),
                                   bytes_read=int(m.group(2))))
    return reads, creates, opens, closes


class ForgeIndex:
    """Entry ranges for the forges a log actually read (index only)."""

    def __init__(self, game_dir, files):
        self.by_file = {}
        self.missing = []
        for rel in sorted(set(files)):
            path = os.path.join(game_dir, rel) if game_dir else None
            if not path or not os.path.exists(path):
                self.missing.append(rel)
                continue
            r = fc.parse_forge(path, rel, read_heads=False)
            ents = sorted((o, z, i) for o, i, z in r["_entries"] if z)
            self.by_file[rel] = (ents, [e[0] for e in ents])

    def hits(self, rel, a, b):
        """Entries overlapping [a,b): [(off,size,id,overlap_bytes)]."""
        if rel not in self.by_file:
            return []
        ents, starts = self.by_file[rel]
        out, k = [], max(bisect.bisect_right(starts, a) - 1, 0)
        while k < len(ents) and ents[k][0] < b:
            o, z, i = ents[k]
            if o + z > a:
                out.append((o, z, i, min(b, o + z) - max(a, o)))
            k += 1
        return out


def add_interval(intervals, a, b):
    """Insert [a,b) into sorted disjoint interval list; return covered."""
    intervals.append((a, b))
    intervals.sort()
    merged, covered = [], 0
    for x, y in intervals:
        if merged and x <= merged[-1][1]:
            merged[-1] = (merged[-1][0], max(merged[-1][1], y))
        else:
            merged.append((x, y))
    intervals[:] = merged
    return sum(y - x for x, y in merged)


def correlate(reads, creates, index, window_reads):
    """For each BC create: candidate entries from the last K reads."""
    bc = [c for c in creates if c["fmt"] in BC_FMT]
    # Precompute per-read entry hits + cumulative entry coverage timeline.
    read_hits = []
    coverage = {}          # (file,id) -> [intervals, size, covered]
    completion_read = {}   # (file,id) -> read index where coverage hit size
    for ri, r in enumerate(reads):
        hits = index.hits(r["file"], r["off"], r["off"] + r["bytes"])
        read_hits.append(hits)
        for o, z, i, _ov in hits:
            key = (r["file"], i)
            st = coverage.setdefault(key, [[], z, 0, o])
            st[2] = add_interval(st[0], max(r["off"], o),
                                 min(r["off"] + r["bytes"], o + z))
            if st[2] >= z and key not in completion_read:
                completion_read[key] = ri
    read_lines = [r["line"] for r in reads]

    results = []
    for ci, c in enumerate(bc):
        n_before = bisect.bisect_left(read_lines, c["line"])
        lo = max(0, n_before - window_reads)
        cand = {}
        for ri in range(lo, n_before):
            r = reads[ri]
            for o, z, i, ov in read_hits[ri]:
                key = (r["file"], i)
                e = cand.setdefault(key, dict(file=r["file"], id=i, off=o,
                                              size=z, last_read=ri,
                                              window_overlap=0))
                e["last_read"] = ri
                e["window_overlap"] += ov
        for key, e in cand.items():
            st = coverage[key]
            e["coverage_frac"] = round(st[2] / st[1], 4) if st[1] else 0
            e["completed_in_window"] = lo <= completion_read.get(key, -1) < n_before
            e["size_fits_payload"] = e["size"] >= c["payload"]
            e["size_ratio"] = round(e["size"] / c["payload"], 2) if c["payload"] else None
            e["reads_ago"] = n_before - 1 - e["last_read"]
        cands = sorted(cand.values(),
                       key=lambda e: (not e["completed_in_window"],
                                      not e["size_fits_payload"], e["reads_ago"]))
        # Exact containment (texcorr logs only): pSysMem inside a read buf.
        exact = []
        if c.get("sysmem"):
            for ri in range(n_before):
                r = reads[ri]
                if r.get("buf") and r["buf"] <= c["sysmem"] < r["buf"] + r["bytes"]:
                    exact.append(dict(file=r["file"],
                                      forge_off=r["off"] + (c["sysmem"] - r["buf"]),
                                      read_index=ri))
        results.append(dict(create_index=ci, line=c["line"],
                            desc=f'{c["w"]}x{c["h"]} mips={c["mips"]} '
                                 f'array={c["array"]} fmt={c["fmt"]} '
                                 f'usage={c["usage"]}',
                            payload=c["payload"], init=c["init"],
                            sysmem=c.get("sysmem"), fnv=c.get("fnv"),
                            reads_before=n_before,
                            candidates=cands, exact=exact))
    return bc, results, read_hits, completion_read


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("log", nargs="?", default=os.path.join(
        here, "..", "build", "boot", "trace27_metal_cap6000.log"))
    ap.add_argument("--game-dir", default=os.path.join(
        here, "..", "game", "Assassin's Creed IV Black Flag"))
    ap.add_argument("--window-reads", type=int, default=32,
                    help="candidate window: last K reads before each BC create")
    ap.add_argument("--examples", type=int, default=5)
    ap.add_argument("--json")
    a = ap.parse_args()

    reads, creates, opens, closes = parse_log(a.log)
    index = ForgeIndex(a.game_dir, [r["file"] for r in reads])
    bc, results, read_hits, completion = correlate(
        reads, creates, index, a.window_reads)

    read_bytes = collections.Counter()
    for r in reads:
        read_bytes[r["file"]] += r["bytes"]
    chunk_sizes = collections.Counter(r["bytes"] for r in reads)
    span = collections.Counter()
    for r, hits in zip(reads, read_hits):
        covered = sum(h[3] for h in hits)
        if len(hits) == 1 and covered == r["bytes"]:
            span["inside_1_entry"] += 1
        elif len(hits) > 1 and covered == r["bytes"]:
            span["spans_entries"] += 1
        elif hits:
            span["partial_entry"] += 1
        else:
            span["no_entry"] += 1
    cand_counts = sorted(len(r["candidates"]) for r in results)
    strong = [r for r in results
              if sum(1 for e in r["candidates"]
                     if e["completed_in_window"] and e["size_fits_payload"]) == 1]
    exact = [r for r in results if r["exact"]]

    print(f"log={a.log}")
    print(f"reads={len(reads)} kinds={dict(collections.Counter(r['kind'] for r in reads))} "
          f"chunk_sizes={chunk_sizes.most_common(5)}")
    print(f"read_bytes_by_file={dict(read_bytes)} total={sum(read_bytes.values())}")
    print(f"read_to_entry_mapping={dict(span)} "
          f"entries_completed={len(completion)} missing_forges={index.missing}")
    print(f"tex2d_creates={len(creates)} bc_creates={len(bc)} "
          f"bc_payload_bytes={sum(c['payload'] for c in bc)}")
    print(f"bc_init_array_known={sum(1 for c in bc if c['init'] is not None)} "
          f"bc_init_nonnull={sum(1 for c in bc if c['init'])} "
          f"bc_sysmem_known={sum(1 for c in bc if c.get('sysmem'))} "
          f"bc_fnv_known={sum(1 for c in bc if c.get('fnv'))}")
    print(f"bc_usage={dict(collections.Counter(c['usage'] for c in bc))} "
          f"bc_fmt={dict(collections.Counter(c['fmt'] for c in bc))}")
    if cand_counts:
        print(f"candidates_per_bc window={a.window_reads} "
              f"min={cand_counts[0]} median={cand_counts[len(cand_counts)//2]} "
              f"max={cand_counts[-1]} zero={sum(1 for n in cand_counts if n == 0)}")
    print(f"bc_with_exactly_1_completed_sizefit_candidate={len(strong)}")
    print(f"bc_with_exact_buf_containment={len(exact)} "
          f"(requires [texcorr] buf=/sub0_sysmem=; 0 on existing logs)")
    for r in results[:a.examples]:
        print(f"\nBC#{r['create_index']} line={r['line']} {r['desc']} "
              f"payload={r['payload']} init={r['init']} "
              f"reads_before={r['reads_before']} candidates={len(r['candidates'])}")
        for e in r["candidates"][:5]:
            print(f"  {e['file']} id={e['id']:#x} off={e['off']:#x} "
                  f"size={e['size']} ratio={e['size_ratio']} "
                  f"coverage={e['coverage_frac']} "
                  f"completed_in_window={e['completed_in_window']} "
                  f"reads_ago={e['reads_ago']}")
    print("\nVERDICT: candidates only -- no content/buffer link in this log, "
          "texture layout NOT proven." if not exact else
          "\nVERDICT: exact containment hits present; verify payload hash "
          "against forge bytes at forge_off before claiming layout.")
    if a.json:
        with open(a.json, "w") as f:
            json.dump(dict(log=a.log, reads=len(reads), bc_creates=len(bc),
                           span=dict(span), results=results), f, indent=1)
        print(f"wrote {a.json}")


if __name__ == "__main__":
    main()
