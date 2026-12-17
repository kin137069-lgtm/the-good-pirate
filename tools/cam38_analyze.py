#!/usr/bin/env python3
"""Phase38 cam38 fixed-pass camera analysis.

Usage: cam38_analyze.py LOG [LOG...] [--after PRESENT]
Per run: per-ordinal (and maxdi/last) eye series path/net/ratio,
eyepos/ent/invt net, tf advance; sample census (frame_di, vs0
updates, hash). Cross-run: eye distance between runs at matched
presents for ord0/maxdi, hash equality at matched presents.
"""
import re, sys, math
from collections import defaultdict

CAP = re.compile(r"\[cam38\] (\w+) present=(\d+) ord=(\d+) "
                 r"eye=([-\d.e+]+),([-\d.e+]+),([-\d.e+]+) "
                 r"eyepos=([-\d.e+]+),([-\d.e+]+),([-\d.e+]+) "
                 r"ent=([-\d.e+]+),([-\d.e+]+),([-\d.e+]+) "
                 r"invt=([-\d.e+]+),([-\d.e+]+),([-\d.e+]+) tf=([-\d.e+]+)")
SAMP = re.compile(r"\[cam38\] sample present=(\d+) frame_di=(\d+) "
                  r"vs0_va=(\w+) vs0_updates=(\d+) max_idx=(\d+) "
                  r"maxdi_ord=(\d+) menu_streak=(\d+) scene_streak=(\d+) "
                  r"tex=(\d+) hash=(\w+) hash_frames=(\d+)")

def load(path):
    caps = defaultdict(list)   # (kind,ord) -> [(present,eye,eyepos,ent,invt,tf)]
    samps = {}
    for line in open(path, errors="replace"):
        m = CAP.search(line)
        if m:
            g = m.groups()
            f = [float(x) for x in g[3:]]
            caps[(g[0], int(g[2]) if g[0]=="ord" else -1)].append(
                (int(g[1]), f[0:3], f[3:6], f[6:9], f[9:12], f[12]))
            continue
        m = SAMP.search(line)
        if m:
            g = m.groups()
            samps[int(g[0])] = dict(di=int(g[1]), va=g[2], upd=int(g[3]),
                                    max_idx=int(g[4]), maxdi_ord=int(g[5]),
                                    menu=int(g[6]), scene=int(g[7]),
                                    tex=int(g[8]), hash=g[9],
                                    hash_frames=int(g[10]))
    return caps, samps

def dist(a, b):
    return math.sqrt(sum((x - y) ** 2 for x, y in zip(a, b)))

def series_stats(rows, idx):
    pts = [r[idx] for r in rows]
    path = sum(dist(pts[i], pts[i + 1]) for i in range(len(pts) - 1))
    net = dist(pts[0], pts[-1]) if len(pts) > 1 else 0.0
    steps = [dist(pts[i], pts[i + 1]) for i in range(len(pts) - 1)]
    steps.sort()
    med = steps[len(steps) // 2] if steps else 0.0
    return path, net, med, (steps[-1] if steps else 0.0)

def main():
    after = 0
    args = []
    it = iter(sys.argv[1:])
    for a in it:
        if a == "--after":
            after = int(next(it))
        else:
            args.append(a)
    runs = []
    for path in args:
        caps, samps = load(path)
        runs.append((path, caps, samps))
        print(f"== {path} after={after}")
        ps = sorted(p for p in samps if p >= after)
        if ps:
            for p in (ps[0], ps[len(ps) // 2], ps[-1]):
                s = samps[p]
                print(f"  sample present={p} di={s['di']} upd={s['upd']} "
                      f"max_idx={s['max_idx']} maxdi_ord={s['maxdi_ord']} "
                      f"tex={s['tex']} hash={s['hash']} "
                      f"hash_frames={s['hash_frames']}")
        for key in sorted(caps, key=lambda k: (k[0] != "ord", k[1])):
            rows = [r for r in caps[key] if r[0] >= after]
            if len(rows) < 3:
                continue
            path_, net, med, mx = series_stats(rows, 1)
            _, netpos, _, _ = series_stats(rows, 2)
            _, netent, _, _ = series_stats(rows, 3)
            _, netinv, _, _ = series_stats(rows, 4)
            print(f"  {key[0]} ord={key[1]} n={len(rows)} "
                  f"p{rows[0][0]}..{rows[-1][0]} "
                  f"eye {rows[0][1]} -> {rows[-1][1]} "
                  f"path={path_:.2f} net={net:.2f} "
                  f"ratio={path_ / net if net > 1e-9 else float('inf'):.2f} "
                  f"med_step={med:.3f} max_step={mx:.2f} "
                  f"eyepos_net={netpos:.2f} ent_net={netent:.2f} "
                  f"invt_net={netinv:.2f} tf {rows[0][5]:.3f}->"
                  f"{rows[-1][5]:.3f}")
    if len(runs) > 1:
        print("== cross-run matched-present eye distance (ord0 / maxdi)")
        base = runs[0]
        for path, caps, samps in runs[1:]:
            for key in (("ord", 0), ("maxdi", None)):
                def series(c):
                    if key[0] == "maxdi":
                        rows = [r for k, v in c.items() if k[0] == "maxdi"
                                for r in v]
                    else:
                        rows = c.get(key, [])
                    return {r[0]: r[1] for r in rows if r[0] >= after}
                a, b = series(base[1]), series(caps)
                common = sorted(set(a) & set(b))
                if not common:
                    print(f"  {path} {key}: no common presents")
                    continue
                ds = [dist(a[p], b[p]) for p in common]
                print(f"  {path} {key}: n={len(common)} "
                      f"p{common[0]}..{common[-1]} dist first={ds[0]:.2f} "
                      f"med={sorted(ds)[len(ds)//2]:.2f} last={ds[-1]:.2f} "
                      f"max={max(ds):.2f}")
            # tf-aligned: eye as function of time-like float (ord0)
            def tfseries(c):
                return sorted((r[5], r[1]) for r in c.get(("ord",0),[])
                              if r[0] >= after)
            ta, tb = tfseries(base[1]), tfseries(caps)
            if ta and tb:
                import bisect
                ds = []
                for tf, eye in tb:
                    i = bisect.bisect_left([x[0] for x in ta], tf)
                    if 0 < i < len(ta):
                        (t0, e0), (t1, e1) = ta[i-1], ta[i]
                        if t1 - t0 < 3.0:
                            f = (tf - t0) / (t1 - t0) if t1 > t0 else 0
                            ei = [e0[k] + f * (e1[k] - e0[k])
                                  for k in range(3)]
                            ds.append((tf, dist(eye, ei)))
                if ds:
                    v = sorted(d for _, d in ds)
                    print(f"  {path} tf-aligned ord0: n={len(ds)} "
                          f"tf{ds[0][0]:.1f}..{ds[-1][0]:.1f} "
                          f"dist med={v[len(v)//2]:.2f} "
                          f"p90={v[int(len(v)*0.9)]:.2f} max={v[-1]:.2f}")
            common = sorted(set(base[2]) & set(samps))
            eq = [p for p in common
                  if base[2][p]["hash"] == samps[p]["hash"]]
            print(f"  {path} hash equal at {len(eq)}/{len(common)} "
                  f"matched presents"
                  + (f" (last equal p{eq[-1]})" if eq else ""))

if __name__ == "__main__":
    main()
