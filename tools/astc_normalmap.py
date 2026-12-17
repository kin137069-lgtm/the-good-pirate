#!/usr/bin/env python3
"""NormalMap ASTC block-size data (phase34 track B).

Reads build/data/astc_stageb_enumeration.json, identifies normal
textures by name, verifies the tangent-space channel signature on a
decoded sample (R,G ~128, B ~255 for BC1-stored normals), and
measures an angular-error PROXY for ASTC block sizes 4x4/5x5/6x6/8x8
on decoded mip0 pixels. No astcenc on this host: this is not an
encode and makes no PSNR/quality claim.

Proxy models (both pessimistic vs real ASTC, which adds multiple
partitions, dual-plane and finer endpoint/weight quantization):
  block-mean : every pixel in a block replaced by the block mean
               normal (pure smoothing bound);
  pca-line   : per block, normals projected onto their first
               principal axis in XY (single-partition 2-endpoint
               interpolation model, like one BC block), Z rebuilt
               as sqrt(1-x^2-y^2). Note the BC1 source already lies
               on a line per 4x4 block, so pca-line 4x4 ~ 0 by
               construction; the informative numbers are 5x5/6x6/8x8
               growth vs the 4x4 block-mean scale.
Angular error is vs the BC-decoded source normal, degrees.

Sample: deterministic size-stratified unique normal textures
(enum 2/3/5, w,h>=256) + largest diffuse controls, center crop
<=1024x1024.
Size deltas are exact ASTC size math over ALL enumerated unique
normal textures, not just the sample.
"""
import argparse, collections, json, mmap, re, struct, sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
GD = ROOT / "game/Assassin's Creed IV Black Flag"
sys.path.insert(0, str(ROOT / "tools"))
from astc_enumerate import decode_entry, mip_sizes, astc_bytes  # noqa: E402


def decode_bc_color(data, w, h, enum):
    """Vectorized BC1 (enum2/3) / BC3-color (enum5) mip0 -> HxWx3 uint8."""
    bb = 8 if enum in (2, 3) else 16
    off = 0 if bb == 8 else 8
    bw, bh = -(-w // 4), -(-h // 4)
    blk = np.frombuffer(data[:bw * bh * bb], dtype=np.uint8) \
        .reshape(bh, bw, bb)
    c = blk[:, :, off:off + 8]
    c0 = c[:, :, 0].astype(np.uint16) | (c[:, :, 1].astype(np.uint16) << 8)
    c1 = c[:, :, 2].astype(np.uint16) | (c[:, :, 3].astype(np.uint16) << 8)

    def expand(v):
        r = ((v >> 11) & 31).astype(np.uint8)
        g = ((v >> 5) & 63).astype(np.uint8)
        b = (v & 31).astype(np.uint8)
        return np.stack([(r << 3) | (r >> 2), (g << 2) | (g >> 4),
                         (b << 3) | (b >> 2)], -1).astype(np.int16)
    col0, col1 = expand(c0), expand(c1)
    four = (c0 > c1) | (bb == 16)
    col2 = np.where(four[..., None], (2 * col0 + col1) // 3,
                    (col0 + col1) // 2)
    col3 = np.where(four[..., None], (col0 + 2 * col1) // 3, 0)
    cols = np.stack([col0, col1, col2, col3], 2)        # bh,bw,4,3
    idx = (c[:, :, 4].astype(np.uint32) | (c[:, :, 5].astype(np.uint32) << 8)
           | (c[:, :, 6].astype(np.uint32) << 16)
           | (c[:, :, 7].astype(np.uint32) << 24))
    sel = np.stack([(idx >> (2 * i)) & 3 for i in range(16)], -1)  # bh,bw,16
    px = np.take_along_axis(cols, sel[..., None], 2)    # bh,bw,16,3
    px = px.reshape(bh, bw, 4, 4, 3).transpose(0, 2, 1, 3, 4) \
        .reshape(bh * 4, bw * 4, 3)
    return px[:h, :w].astype(np.uint8)


_files = {}


def extract(rec):
    p = rec["primary"]
    if p["forge"] not in _files:
        f = open(GD / p["forge"], "rb")
        _files[p["forge"]] = (f, mmap.mmap(f.fileno(), 0,
                                           access=mmap.ACCESS_READ))
    mm = _files[p["forge"]][1]
    entry = bytes(mm[p["entry_off"]:p["entry_off"] + p["entry_size"]])
    dec, tab, _, _tab2 = decode_entry(entry)
    assert tab == p["chunk_table_off"]
    return dec[p["dec_mip0_off"]:p["dec_mip0_off"] + rec["chain_bytes"]]


def angular_proxy(px):
    """px HxWx3 uint8 normal map -> {bw: (mean_deg,p95, pca_mean,pca_p95)}"""
    n = px.astype(np.float64) / 127.5 - 1.0
    n /= np.maximum(np.linalg.norm(n, axis=2, keepdims=True), 1e-9)
    h, w = px.shape[:2]
    out = {}
    for bw in (4, 5, 6, 8):
        hh, ww = h // bw * bw, w // bw * bw
        blocks = n[:hh, :ww].reshape(hh // bw, bw, ww // bw, bw, 3) \
            .transpose(0, 2, 1, 3, 4).reshape(-1, bw * bw, 3)
        mean = blocks.mean(1, keepdims=True)
        mean /= np.maximum(np.linalg.norm(mean, axis=2, keepdims=True), 1e-9)
        cos = np.clip((blocks * mean).sum(2), -1, 1)
        ang = np.degrees(np.arccos(cos)).ravel()
        # PCA line in XY
        xy = blocks[:, :, :2]
        mu = xy.mean(1, keepdims=True)
        d = xy - mu
        cov = np.einsum("nki,nkj->nij", d, d) / d.shape[1]
        _ev, evec = np.linalg.eigh(cov)
        axis = evec[:, :, 1]                            # principal
        t = np.einsum("nki,ni->nk", d, axis)
        proj_xy = mu[:, 0, :][:, None, :] + t[..., None] * axis[:, None]
        z = np.sqrt(np.clip(1 - (proj_xy ** 2).sum(2), 0, 1))
        proj = np.concatenate([proj_xy, z[..., None]], 2)
        proj /= np.maximum(np.linalg.norm(proj, axis=2, keepdims=True), 1e-9)
        cos2 = np.clip((blocks * proj).sum(2), -1, 1)
        ang2 = np.degrees(np.arccos(cos2)).ravel()
        out[bw] = (float(ang.mean()), float(np.percentile(ang, 95)),
                   float(ang2.mean()), float(np.percentile(ang2, 95)),
                   ang.size)
    return out


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--sample", type=int, default=12)
    ap.add_argument("--json-out", default="")
    args = ap.parse_args(argv)
    enum_data = json.load(open(ROOT / "build/data"
                               "/astc_stageb_enumeration.json"))
    recs = enum_data["entries"]
    normals = [r for r in recs
               if any(re.search(r"normal", n, re.I) for n in r["names"])]
    print(f"unique normal-named: {len(normals)} chain_bytes="
          f"{sum(r['chain_bytes'] for r in normals)} locations="
          f"{sum(r['locations'] for r in normals)}")
    by_enum = collections.defaultdict(lambda: [0, 0, 0])
    for r in normals:
        e = by_enum[r["enum"]]
        e[0] += 1
        e[1] += r["chain_bytes"]
        e[2] += r["locations"]
    print("by enum (unique, chain_bytes, locations):",
          {k: v for k, v in sorted(by_enum.items())})
    dims = collections.Counter((r["w"], r["h"], r["mips"], r["enum"])
                               for r in normals)
    print("dims top:", dims.most_common(12))
    bc_normals = [r for r in normals if r["enum"] != 0]
    for bw in (4, 5, 6, 8):
        tot = sum(astc_bytes(r["w"], r["h"], r["mips"], r["slices"], bw)
                  for r in bc_normals)
        print(f"ASTC {bw}x{bw} all unique BC-enum normals: {tot} B "
              f"({tot / sum(r['chain_bytes'] for r in bc_normals):.4f}x BC)")
    # sample decode + proxy
    pool = sorted([r for r in normals if r["enum"] in (2, 3, 5)
                   and r["w"] >= 256 and r["h"] >= 256],
                  key=lambda r: -r["chain_bytes"])
    # stratified across size range, not just largest character maps
    idx = [round(i * (len(pool) - 1) / max(args.sample - 1, 1))
           for i in range(args.sample)] if pool else []
    cand = [pool[i] for i in idx]
    diffuse = sorted([r for r in recs if r["enum"] in (2, 3)
                      and any("diffuse" in n.lower() for n in r["names"])
                      and r["w"] >= 256 and r["h"] >= 256],
                     key=lambda r: -r["chain_bytes"])[:6]
    result = {"sample": [], "diffuse_control": []}
    for label, sel in (("sample", cand), ("diffuse_control", diffuse)):
        agg = collections.defaultdict(lambda: [0.0, 0.0, 0])
        for r in sel:
            data = extract(r)
            ms = mip_sizes(r["w"], r["h"], r["mips"], r["enum"])
            px = decode_bc_color(data[:ms[0]], r["w"], r["h"], r["enum"])
            ch_mean = px.reshape(-1, 3).mean(0)
            ch_sd = px.reshape(-1, 3).std(0)
            bfrac = float((px[:, :, 2] > 200).mean())
            y0 = max(0, (r["h"] - 1024) // 2)
            x0 = max(0, (r["w"] - 1024) // 2)
            crop = px[y0:y0 + 1024, x0:x0 + 1024]
            proxy = angular_proxy(crop) if label == "sample" else None
            print(f"{label} {r['name'][:64]} enum{r['enum']} "
                  f"{r['w']}x{r['h']} mips{r['mips']} chain={r['chain_bytes']}"
                  f" meanRGB={np.round(ch_mean,1)} sd={np.round(ch_sd,1)}"
                  f" B>200={bfrac:.3f}")
            if proxy:
                for bw, (m1, p1, m2, p2, npx) in proxy.items():
                    print(f"  {bw}x{bw} blockmean {m1:.3f}/{p1:.3f}deg "
                          f"pca-line {m2:.3f}/{p2:.3f}deg (mean/p95)")
                    a = agg[bw]
                    a[0] += m1 * npx
                    a[1] += m2 * npx
                    a[2] += npx
            result[label].append(dict(
                name=r["name"], enum=r["enum"], w=r["w"], h=r["h"],
                mips=r["mips"], chain_bytes=r["chain_bytes"],
                mean_rgb=[float(x) for x in ch_mean],
                sd_rgb=[float(x) for x in ch_sd], b_gt200=bfrac,
                proxy={str(k): v[:4] for k, v in (proxy or {}).items()}))
        if agg:
            print(f"{label} pixel-weighted proxy means:")
            for bw in sorted(agg):
                a = agg[bw]
                print(f"  {bw}x{bw} blockmean {a[0]/a[2]:.3f}deg "
                      f"pca-line {a[1]/a[2]:.3f}deg over {a[2]} px")
                result[f"{label}_agg_{bw}"] = [a[0] / a[2], a[1] / a[2], a[2]]
    if args.json_out:
        Path(args.json_out).write_text(json.dumps(result, indent=1))
        print("wrote", args.json_out)
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
