#!/usr/bin/env python3
"""Phase 37 cam37 log analyzer (host-side, offline).

Usage: cam37_analyze.py sustained.log noinput.log [--after 9000]

Parses [cam37] sample/cb/mat/matfull/floats/slot lines and [watch36]
input lines. Reports, per run: pass-census evolution, most-updated CB
identities, matrix-candidate translation trajectories (path length, net
displacement, speed, direction consistency) and moving float triples in
the top CB snapshots. Cross-run: matches CBs by (width, matrix offset)
and compares translation trajectories aligned by Present.

A matrix candidate is a hypothesis. Camera/input proof requires a
trajectory that differs between sustained-input and no-input runs beyond
timing jitter, or moves identically in both (self-running scene).
"""
import math
import re
import sys
from collections import defaultdict

KV = re.compile(r"(\w+)=([-\w.,]+)")


def parse(path):
    d = {"sample": [], "cb": [], "mat": [], "matfull": [], "floats": [],
         "slot": [], "colors": [], "viewports": [], "input": []}
    for line in open(path, errors="replace"):
        if line.startswith("[cam37] "):
            kind = line.split()[1]
            if kind in d:
                kv = dict(KV.findall(line))
                if kind == "floats":
                    m = re.search(r" f=([-\d.eE+,naninf]+)", line)
                    kv["f"] = [float(x) for x in m.group(1).split(",")] \
                        if m else []
                if kind == "matfull":
                    m = re.search(r" m=([-\d.eE+,naninf]+)", line)
                    kv["m"] = [float(x) for x in m.group(1).split(",")] \
                        if m else []
                d[kind].append(kv)
        elif line.startswith("[watch36] input"):
            d["input"].append(dict(KV.findall(line)))
    return d


def fnum(kv, k, dflt=0.0):
    try:
        return float(kv.get(k, dflt))
    except ValueError:
        return dflt


def vec(s):
    return [float(x) for x in s.split(",")]


def traj_stats(pts):
    """pts: [(present, [x,y,z])] sorted. Returns dict or None."""
    if len(pts) < 3:
        return None
    path = 0.0
    for (_, a), (_, b) in zip(pts, pts[1:]):
        path += math.dist(a, b)
    net = math.dist(pts[0][1], pts[-1][1])
    span = pts[-1][0] - pts[0][0]
    return {"n": len(pts), "p0": pts[0][0], "p1": pts[-1][0],
            "path": path, "net": net,
            "speed_per_1000": path / span * 1000 if span else 0,
            "consistency": net / path if path else 0,
            "start": pts[0][1], "end": pts[-1][1]}


def report_run(name, d, after):
    print(f"\n## run {name}")
    if d["input"]:
        last = d["input"][-1]
        print(f"input last: seq={last.get('seq')} "
              f"kb_down={last.get('kb_down_polls')} "
              f"mouse_delta={last.get('mouse_delta_polls')} "
              f"sum_dx={last.get('sum_dx')} sum_dy={last.get('sum_dy')}")
    print("\npass census (every ~1000 presents):")
    print("present DI/frame idx/frame Draw/frame Dispatch/frame "
          "clearRTV/frame colors omRTdistinct vpdistinct mapCB/frame "
          "setCB/frame execlist/frame dtex dbuffer")
    last_p = -10**9
    for s in d["sample"]:
        p = int(fnum(s, "present"))
        if p - last_p < 950 and s is not d["sample"][-1]:
            continue
        last_p = p
        fr = max(fnum(s, "frames"), 1)
        print(f"{p} {fnum(s,'DI_per_frame'):.1f} "
              f"{fnum(s,'idx_sum')/fr:.0f} {fnum(s,'Draw')/fr:.1f} "
              f"{fnum(s,'Dispatch')/fr:.1f} {fnum(s,'clear_rtv')/fr:.2f} "
              f"{s.get('clear_colors')} {s.get('om_rt_distinct')} "
              f"{s.get('vp_distinct')} {fnum(s,'map_cb')/fr:.1f} "
              f"{fnum(s,'setcb')/fr:.1f} {fnum(s,'execlist')/fr:.2f} "
              f"{s.get('dtex')} {s.get('dbuffer')}")
    if d["colors"]:
        seen = {}
        for c in d["colors"]:
            seen.setdefault(c.get("c", ""), c.get("present"))
        print("clear colour sets (first present):",
              {v: k for k, v in list(seen.items())[:12]})
    if d["viewports"]:
        seen = {}
        for c in d["viewports"]:
            seen.setdefault(c.get("v", ""), c.get("present"))
        print("viewport sets (first present):",
              {v: k for k, v in list(seen.items())[:12]})
    # CB identities by (va,width), present>=after
    cbs = defaultdict(list)
    for c in d["cb"]:
        if fnum(c, "present") >= after:
            cbs[(c["va"], c["width"])].append(c)
    print(f"\nCBs in top set present>={after}: {len(cbs)} distinct va/width")
    for (va, w), rows in sorted(cbs.items(),
                                key=lambda kv: -len(kv[1]))[:12]:
        upd = [fnum(r, "upd_interval") for r in rows]
        print(f"  va={va} width={w} samples={len(rows)} "
              f"upd_interval mean={sum(upd)/len(upd):.0f} "
              f"min={min(upd):.0f} max={max(upd):.0f} "
              f"ranks={sorted(set(r['rank'] for r in rows))}")
    # slot bindings present>=after: modal va per stage/slot
    slots = defaultdict(lambda: defaultdict(int))
    for s in d["slot"]:
        if fnum(s, "present") >= after:
            slots[(s["stage"], s["slot"])][s["va"]] += int(
                fnum(s, "binds"))
    print("slot bindings (stage slot -> top va binds):")
    for (stg, sl), vas in sorted(slots.items()):
        top = max(vas.items(), key=lambda kv: kv[1])
        print(f"  {stg}{sl} va={top[0]} binds={top[1]} "
              f"distinct_va={len(vas)}")
    # matrix trajectories
    mats = defaultdict(list)
    for m in d["mat"]:
        if fnum(m, "present") >= after and m.get("k") == "0":
            mats[(m["va"], m["off"])].append(m)
    print(f"\nmatrix trajectories (k=0, present>={after}):")
    out = {}
    for (va, off), rows in sorted(mats.items(),
                                  key=lambda kv: -len(kv[1])):
        rows.sort(key=lambda r: fnum(r, "present"))
        width = next((c["width"] for c in d["cb"]
                      if c["va"] == va), "?")
        for label in ("t_row", "t_col"):
            pts = [(int(fnum(r, "present")), vec(r[label]))
                   for r in rows]
            st = traj_stats(pts)
            if st and st["path"] > 1e-9:
                print(f"  va={va} width={width} off={off} {label} "
                      f"score~{rows[-1].get('score')} pat={rows[-1].get('pat')} "
                      f"n={st['n']} p{st['p0']}-{st['p1']} "
                      f"path={st['path']:.3f} net={st['net']:.3f} "
                      f"speed/1000p={st['speed_per_1000']:.3f} "
                      f"consistency={st['consistency']:.2f} "
                      f"start={[round(x,3) for x in st['start']]} "
                      f"end={[round(x,3) for x in st['end']]}")
                out[(width, off, label)] = (va, pts, st)
        # static candidate note
        if rows and all(r["t_row"] == rows[0]["t_row"] and
                        r["t_col"] == rows[0]["t_col"] for r in rows):
            print(f"  va={va} width={width} off={off} STATIC "
                  f"t_row={rows[0]['t_row']} t_col={rows[0]['t_col']} "
                  f"score={rows[0].get('score')} pat={rows[0].get('pat')}")
    # forward-vector rotation from matfull (row2 / col2 readings)
    fulls = defaultdict(list)
    for m in d["matfull"]:
        if fnum(m, "present") >= after and len(m.get("m", [])) == 16:
            fulls[(m["va"], m["off"])].append(m)
    for (va, off), rows in sorted(fulls.items(),
                                  key=lambda kv: -len(kv[1]))[:6]:
        rows.sort(key=lambda r: fnum(r, "present"))
        for label, idx in (("row2", (8, 9, 10)), ("col2", (2, 6, 10)),
                           ("row0", (0, 1, 2)), ("col0", (0, 4, 8))):
            angs = []
            prev = None
            total = 0.0
            for r in rows:
                v = [r["m"][i] for i in idx]
                n = math.sqrt(sum(x * x for x in v))
                if n < 1e-6:
                    continue
                v = [x / n for x in v]
                if prev is not None:
                    dot = max(-1.0, min(1.0, sum(a * b for a, b
                                                 in zip(prev, v))))
                    total += math.degrees(math.acos(dot))
                prev = v
                angs.append(v)
            if angs and total > 0.01:
                print(f"  rot va={va} off={off} {label} total_turn="
                      f"{total:.2f}deg over {len(angs)} samples "
                      f"first={[round(x,3) for x in angs[0]]} "
                      f"last={[round(x,3) for x in angs[-1]]}")
    # moving float triples in top-CB snapshots
    floats = defaultdict(list)
    for fl in d["floats"]:
        if fnum(fl, "present") >= after and fl.get("f"):
            floats[fl["va"]].append(fl)
    # named $Globals fields (DXBC RDEF, VS slot0/PS slot0, stable
    # offsets across 400 VS): g_EyeWorldPosition@224B=float56,
    # g_InverseView@304B=float76..91, g_WorldEntityPosition@480B=
    # float120, g_EyePosition@640B=float160 (beyond 128-float dump).
    named = [("g_EyeWorldPosition", 56), ("g_WorldEntityPosition", 120),
             ("g_InverseView_t_row", 88), ("g_SkySpritePosition", 48)]
    print("\nnamed $Globals field trajectories:")
    for va, rows in floats.items():
        rows.sort(key=lambda r: fnum(r, "present"))
        if len(rows) < 5:
            continue
        for label, i in named:
            if min(len(r["f"]) for r in rows) < i + 3:
                continue
            pts = [(int(fnum(r, "present")), r["f"][i:i + 3])
                   for r in rows]
            st = traj_stats(pts)
            if st:
                print(f"  va={va} {label} float[{i}] n={st['n']} "
                      f"path={st['path']:.3f} net={st['net']:.3f} "
                      f"speed/1000p={st['speed_per_1000']:.3f} "
                      f"consistency={st['consistency']:.2f} "
                      f"start={[round(x,3) for x in st['start']]} "
                      f"end={[round(x,3) for x in st['end']]}")
    print("\nmoving float triples (path>0.01, top by path):")
    cands = []
    for va, rows in floats.items():
        rows.sort(key=lambda r: fnum(r, "present"))
        if len(rows) < 5:
            continue
        nf = min(len(r["f"]) for r in rows)
        for i in range(nf - 2):
            pts = [(int(fnum(r, "present")), r["f"][i:i + 3])
                   for r in rows]
            if any(abs(x) > 1e7 or x != x for _, p in pts for x in p):
                continue
            st = traj_stats(pts)
            if st and st["path"] > 0.01:
                cands.append((st["path"], va, i, st))
    for path, va, i, st in sorted(cands, reverse=True)[:20]:
        print(f"  va={va} float[{i}:{i+3}] n={st['n']} "
              f"path={path:.3f} net={st['net']:.3f} "
              f"speed/1000p={st['speed_per_1000']:.3f} "
              f"consistency={st['consistency']:.2f} "
              f"start={[round(x,3) for x in st['start']]} "
              f"end={[round(x,3) for x in st['end']]}")
    return out


def main():
    after = 9000
    args = []
    it = iter(sys.argv[1:])
    for a in it:
        if a == "--after":
            after = int(next(it))
        else:
            args.append(a)
    runs = {}
    for path in args:
        name = path.split("/")[-1]
        runs[name] = report_run(name, parse(path), after)
    if len(runs) == 2:
        (n1, r1), (n2, r2) = list(runs.items())
        print(f"\n## cross-run matrix match by (width,off,label): "
              f"{n1} vs {n2}")
        for key in sorted(set(r1) & set(r2), key=str):
            va1, pts1, st1 = r1[key]
            va2, pts2, st2 = r2[key]
            m2 = {p: v for p, v in pts2}
            diffs = [math.dist(v, m2[p]) for p, v in pts1 if p in m2]
            print(f"  {key} va {va1}/{va2} speed/1000p "
                  f"{st1['speed_per_1000']:.3f} vs "
                  f"{st2['speed_per_1000']:.3f} net {st1['net']:.3f} vs "
                  f"{st2['net']:.3f} aligned_diff mean="
                  f"{sum(diffs)/len(diffs) if diffs else float('nan'):.3f} "
                  f"max={max(diffs) if diffs else float('nan'):.3f} "
                  f"n_aligned={len(diffs)}")


if __name__ == "__main__":
    main()
