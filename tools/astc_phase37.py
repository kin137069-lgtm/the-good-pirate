#!/usr/bin/env python3
"""AC4 ASTC phase37 track A: transcode sample -> scale extrapolation.

Encodes a stratified sample of unique BC chains (stage-B enumeration)
with the pinned local astcenc 5.7.1 (tools/astcenc/bin/astcenc-avx2),
measures PSNR vs BC decode (ASTC decoded back with astcenc -dl; an
-cs/-ds sRGB subset is measured for comparison), timing per MP, and
exact payload size vs the phase34/35 proxy size math. Extrapolates
time/size to all 10,279 unique BC chains (18,415 unique incl. raw
keep-raw). Writes a v1 sidecar manifest prototype (src/metal/
astc_sidecar.h format, sample chains only, policy block, full mip
chains slice-major) + JSON results. Sample only: nothing else is
transcoded, no game data modified, PLAN/README untouched.

Policy (phase34/35): enum2 BC1 opaque -> ASTC 6x6; enum3 BC1 1-bit
alpha -> ASTC 6x6 alpha-preserving; enum4 BC2 / enum5 BC3 -> ASTC
4x4 (byte-neutral); BC1 normals -> 6x6 (5x5 fallback); raw
enum0/7/8/9 keep raw, not in sidecar. Profile: DXGI formats are
UNORM (71/74/77) and MTL ids are ASTC LDR, so main encode is
-cl / decode -dl (linear); -cs/-ds would be for sRGB formats.

Usage: astc_phase37.py [--list]   (--list: print sample picks only)
Outputs: build/data/astc_phase37.json,
         build/data/astc_phase37_sample_sidecar.bin
Work files: /tmp/ac4astc37/ (PNG intermediates, .astc payloads).
"""
import argparse, collections, concurrent.futures, hashlib, json
import math, os, re, struct
import subprocess, sys, time
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from astc_enumerate import mip_sizes, astc_bytes          # noqa: E402
from astc_sidecar import decode_bc_mip0                   # noqa: E402
import astc_phase35 as p35                                # noqa: E402

ASTCENC = ROOT / "tools/astcenc/bin/astcenc-avx2"
WORK = Path("/tmp/ac4astc37")
ENTRIES = p35.ENTRIES
DXGI = {2: 71, 3: 71, 4: 74, 5: 77}
POLICY_BLOCK = {2: 6, 3: 6, 4: 4, 5: 4}


def cls_of(rec):
    n = rec["name"].lower()
    for c in ("normal", "diffuse", "specular", "mask"):
        if c in n:
            return c
    return "other"


# ---- numpy BC decoder (validated vs astc_sidecar.decode_bc_mip0) ----
def _rgb565_np(v):
    r, g, b = (v >> 11) & 31, (v >> 5) & 63, v & 31
    return np.stack([(r << 3) | (r >> 2), (g << 2) | (g >> 4),
                     (b << 3) | (b >> 2)], -1).astype(np.int32)


def decode_bc_np(data, w, h, fmt):
    """RGBA uint8 (h,w,4); semantics identical to decode_bc_mip0."""
    bb = 8 if fmt == 71 else 16
    bw, bh = -(-w // 4), -(-h // 4)
    blk = np.frombuffer(data[:bw * bh * bb], np.uint8).reshape(bh, bw, bb)
    col = blk[:, :, bb - 8:]
    c0 = col[:, :, 0].astype(np.uint16) | (col[:, :, 1].astype(np.uint16) << 8)
    c1 = col[:, :, 2].astype(np.uint16) | (col[:, :, 3].astype(np.uint16) << 8)
    idx = (col[:, :, 4].astype(np.uint32) | (col[:, :, 5].astype(np.uint32) << 8)
           | (col[:, :, 6].astype(np.uint32) << 16)
           | (col[:, :, 7].astype(np.uint32) << 24))
    sel = ((idx[:, :, None] >> (2 * np.arange(16, dtype=np.uint32))) & 3)
    col0, col1 = _rgb565_np(c0), _rgb565_np(c1)
    four = (c0 > c1) | (fmt != 71)
    pal = np.empty((bh, bw, 4, 3), np.int32)
    pal[:, :, 0], pal[:, :, 1] = col0, col1
    pal[:, :, 2] = np.where(four[:, :, None], (2 * col0 + col1) // 3,
                            (col0 + col1) // 2)
    pal[:, :, 3] = np.where(four[:, :, None], (col0 + 2 * col1) // 3, 0)
    rgb = pal[np.arange(bh)[:, None, None], np.arange(bw)[None, :, None],
              sel]
    if fmt == 71:
        alpha = np.where((sel == 3) & ~four[:, :, None], 0, 255)
    elif fmt == 74:
        nib = blk[:, :, :8]
        alpha = np.empty((bh, bw, 16), np.int32)
        alpha[:, :, 0::2] = (nib & 15) * 17
        alpha[:, :, 1::2] = (nib >> 4) * 17
    else:
        a0 = blk[:, :, 0].astype(np.int32)
        a1 = blk[:, :, 1].astype(np.int32)
        ramp = np.empty((bh, bw, 8), np.int32)
        ramp[:, :, 0], ramp[:, :, 1] = a0, a1
        for i in range(1, 7):
            ramp[:, :, i + 1] = np.where(a0 > a1,
                                     ((7 - i) * a0 + i * a1) // 7,
                                     ((5 - i) * a0 + i * a1) // 5 if i < 5
                                     else (0 if i == 5 else 255))
        bits = np.zeros((bh, bw), np.uint64)
        for i in range(6):
            bits |= blk[:, :, 2 + i].astype(np.uint64) << (8 * i)
        asel = ((bits[:, :, None] >> (3 * np.arange(16, dtype=np.uint64))) & 7)
        alpha = ramp[np.arange(bh)[:, None, None],
                     np.arange(bw)[None, :, None], asel.astype(np.intp)]
    rgba = np.concatenate([rgb, alpha[:, :, :, None]], -1)
    rgba = rgba.reshape(bh, bw, 4, 4, 4).transpose(0, 2, 1, 3, 4)
    return rgba.reshape(bh * 4, bw * 4, 4)[:h, :w].astype(np.uint8)


def validate_decoder():
    rng = np.random.default_rng(37)
    for fmt in (71, 74, 77):
        for (w, h) in ((16, 16), (13, 7), (4, 4), (1, 1), (32, 1)):
            bb = 8 if fmt == 71 else 16
            data = rng.integers(0, 256, -(-w // 4) * -(-h // 4) * bb,
                                dtype=np.uint8).tobytes()
            ref = np.array(decode_bc_mip0(data, w, h, fmt),
                           np.uint8).reshape(h, w, 4)
            got = decode_bc_np(data, w, h, fmt)
            assert np.array_equal(ref, got), (fmt, w, h)
    return "numpy BC decoder == decode_bc_mip0 on random blocks " \
           "(71/74/77, 16x16/13x7/4x4/1x1/32x1)"


# ---- sample selection: deterministic median by primary entry size ----
def pick(pred, max_entry=24_000_000):
    sel = [r for r in ENTRIES if pred(r)
           and r["primary"]["entry_size"] <= max_entry]
    assert sel, "empty stratum"
    sel.sort(key=lambda r: (r["primary"]["entry_size"], r["name"],
                            r["sha256"]))
    return sel[len(sel) // 2], len(sel)


def strata():
    E = lambda en, **kw: (lambda r: r["enum"] == en and
                          all(r[k] == v for k, v in kw.items()))
    C = lambda c: (lambda r: cls_of(r) == c)
    both = lambda *ps: (lambda r: all(p(r) for p in ps))
    # (label, predicate, core=all-3-blocks mip0, extra blocks mip0)
    return [
        ("e2 normal 1024 mips", both(E(2, w=1024, h=1024), C("normal"),
         lambda r: r["mips"] == 11), True, ()),
        ("e2 normal 512 mips", both(E(2, w=512, h=512), C("normal"),
         lambda r: r["mips"] == 10), True, ()),
        ("e2 diffuse 1024 mips", both(E(2, w=1024, h=1024), C("diffuse"),
         lambda r: r["mips"] == 11), True, ()),
        ("e2 diffuse 512 mips", both(E(2, w=512, h=512), C("diffuse"),
         lambda r: r["mips"] == 10), True, ()),
        ("e2 specular 512 mips", both(E(2, w=512, h=512), C("specular"),
         lambda r: r["mips"] == 10), True, ()),
        ("e3 tile 256 mips1", E(3, w=256, h=256, mips=1), True, ()),
        ("e3 diffuse 1024 mips", both(E(3, w=1024, h=1024), C("diffuse"),
         lambda r: r["mips"] == 11), True, ()),
        ("e3 diffuse 512 mips", both(E(3, w=512, h=512), C("diffuse"),
         lambda r: r["mips"] == 10), True, ()),
        ("e4 BC2 128 mips1", E(4, w=128, h=128, mips=1), True, ()),
        ("e4 BC2 512", E(4, w=512, h=512), True, ()),
        ("e5 diffuse 1024 mips", both(E(5, w=1024, h=1024), C("diffuse"),
         lambda r: r["mips"] == 11), True, ()),
        ("e5 diffuse 512 mips", both(E(5, w=512, h=512), C("diffuse"),
         lambda r: r["mips"] == 10), True, ()),
        ("e5 128 mips1", E(5, w=128, h=128, mips=1), True, ()),
        ("e5 256 mips1", E(5, w=256, h=256, mips=1), True, ()),
        # extra strata: policy block (+ named alternative) mip0 only
        ("e2 normal 2048 mips", both(E(2, w=2048, h=2048), C("normal"),
         lambda r: r["mips"] == 12), False, (5,)),
        ("e5 diffuse 2048 mips", both(E(5, w=2048, h=2048), C("diffuse"),
         lambda r: r["mips"] == 12), False, (6,)),
        ("e2 other 256 mips", both(E(2, w=256, h=256, slices=1),
         C("other"), lambda r: r["mips"] == 9), False, ()),
        ("e2 small 64 mips1", E(2, w=64, h=64, mips=1), False, ()),
        ("e2 cubemap 256 slices6", both(E(2, w=256, h=256, slices=6),
         lambda r: r["mips"] == 9), False, ()),
        ("e3 256x128 mips1", E(3, w=256, h=128, mips=1), False, ()),
        ("e4 BC2 256x128 mips1", E(4, w=256, h=128, mips=1), False, ()),
        ("e5 small 64 mips1", E(5, w=64, h=64, mips=1), False, ()),
    ]


# ---- encode / decode / metrics ----
_cache = {}
_stats = collections.Counter()


def run_astcenc(args):
    """Returns (wall_s, coding_wall_s, child_cpu_s). CPU time via
    wait4 rusage: load-independent core-seconds (parallel tracks
    saturate this VM, so wall coding time is not a rate measure)."""
    out_path = WORK / f"astcenc_{os.getpid()}_{time.time_ns()}.log"
    t0 = time.time()
    with open(out_path, "wb") as fh:
        proc = subprocess.Popen([str(ASTCENC)] + args, stdout=fh,
                                stderr=subprocess.STDOUT)
        _pid, status, ru = os.wait4(proc.pid, 0)
    wall = time.time() - t0
    text = out_path.read_text(errors="replace")
    out_path.unlink()
    assert os.WIFEXITED(status) and os.WEXITSTATUS(status) == 0, \
        (args, text)
    m = re.search(r"Coding time:\s+([\d.]+) s", text)
    return wall, float(m.group(1)) if m else None, \
        ru.ru_utime + ru.ru_stime


def encode_mip(rec, label, slice_i, mip, block, quality, profile, opts,
               src_rgba):
    """Encode one mip image; return dict(payload, metrics, timing).
    Cached on (sha, slice, mip, block, quality, profile, opts)."""
    key = (rec["sha256"], slice_i, mip, block, quality, profile, opts)
    if key in _cache:
        return _cache[key]
    h, w = src_rgba.shape[:2]
    tag = hashlib.sha256(repr(key).encode()).hexdigest()[:12]
    png = WORK / f"in_{tag}.png"
    astc = WORK / f"out_{tag}.astc"
    dec = WORK / f"dec_{tag}.png"
    Image.fromarray(src_rgba, "RGBA").save(png, compress_level=1)
    enc = "-cl" if profile == "linear" else "-cs"
    wall, coding, cpu = run_astcenc([enc, str(png), str(astc),
                                f"{block}x{block}", f"-{quality}",
                                "-j", "1"] + list(opts))
    raw = astc.read_bytes()
    assert raw[:4] == bytes([0x13, 0xAB, 0xA1, 0x5C]), raw[:4]
    assert raw[4] == block and raw[5] == block
    dims = struct.unpack_from("<III", raw, 7)  # 24-bit fields, low bytes
    payload = raw[16:]
    expect = (-(-w // block)) * (-(-h // block)) * 16
    assert len(payload) == expect, (label, mip, block, len(payload), expect)
    dwall, _, dcpu = run_astcenc(["-dl" if profile == "linear" else "-ds",
                            str(astc), str(dec)])
    got = np.asarray(Image.open(dec).convert("RGBA"))
    assert got.shape == src_rgba.shape, (got.shape, src_rgba.shape)
    a = src_rgba.astype(np.float64)
    b = got.astype(np.float64)
    d = a - b
    opaque = a[:, :, 3] == 255
    out = dict(
        payload=payload, block=block, quality=quality, profile=profile,
        opts=list(opts), w=w, h=h, px=w * h,
        payload_bytes=len(payload), expect_bytes=expect,
        encode_wall_s=wall, coding_s=coding, cpu_s=cpu,
        decode_wall_s=dwall, decode_cpu_s=dcpu,
        sse_rgb=float((d[:, :, :3] ** 2).sum()),
        sse_rgba=float((d ** 2).sum()),
        sse_alpha=float((d[:, :, 3] ** 2).sum()),
        sse_rgb_opaque=float((d[:, :, :3][opaque] ** 2).sum())
        if opaque.any() else 0.0,
        n_opaque=int(opaque.sum()),
        alpha_mae_sum=float(np.abs(d[:, :, 3]).sum()),
        src_alpha0=int((a[:, :, 3] == 0).sum()),
        src_alpha_lt128=int((a[:, :, 3] < 128).sum()),
        dec_alpha_lt128=int((b[:, :, 3] < 128).sum()),
        alpha_class_flip=int(((a[:, :, 3] < 128) !=
                              (b[:, :, 3] < 128)).sum()),
    )
    if cls_of(rec) == "normal":
        def nrm(x):
            v = x[:, :, :3] / 127.5 - 1.0
            ln = np.linalg.norm(v, axis=-1)
            return v, ln
        va, la = nrm(a)
        vb, lb = nrm(b)
        valid = (la >= 0.5) & (lb >= 0.5)
        cos = np.clip((va[valid] * vb[valid]).sum(-1) /
                      (la[valid] * lb[valid]), -1, 1)
        ang = np.degrees(np.arccos(cos))
        out.update(ang_n=int(valid.sum()), ang_sum=float(ang.sum()),
                   ang_gt5=int((ang > 5).sum()),
                   ang_median=float(np.median(ang)),
                   ang_p95=float(np.percentile(ang, 95)),
                   ang_max=float(ang.max()) if len(ang) else None,
                   src_invalid_normal=int((la < 0.5).sum()))
    _cache[key] = out
    _stats["encodes"] += 1
    _stats["encode_px"] += w * h
    print(f"  enc {label} s{slice_i} mip{mip} {w}x{h} {block}x{block} "
          f"{quality} {profile} {' '.join(opts)} cpu={cpu:.3f}s "
          f"psnr_rgb={psnr(out['sse_rgb'], out['px'] * 3):.2f}",
          flush=True)
    return out


def psnr(sse, n):
    if n == 0:
        return None
    if sse == 0:
        return float("inf")
    return 10 * math.log10(255 ** 2 / (sse / n))


def pub(e):
    """JSON-safe view of an encode result (no payload)."""
    d = {k: v for k, v in e.items() if k != "payload"}
    d["psnr_rgb"] = round(psnr(e["sse_rgb"], e["px"] * 3), 3)
    d["psnr_rgba"] = round(psnr(e["sse_rgba"], e["px"] * 4), 3)
    d["psnr_alpha"] = (round(psnr(e["sse_alpha"], e["px"]), 3)
                       if e["sse_alpha"] else None)
    d["psnr_rgb_opaque"] = (round(psnr(e["sse_rgb_opaque"],
                                       e["n_opaque"] * 3), 3)
                            if e["n_opaque"] else None)
    d["s_per_mp_cpu"] = round(e["cpu_s"] / e["px"] * 1e6, 3)
    for k in ("encode_wall_s", "coding_s", "cpu_s",
              "decode_wall_s", "decode_cpu_s"):
        d[k] = round(d[k], 4)
    return d


def pooled(encs):
    px = sum(e["px"] for e in encs)
    out = dict(n_encodes=len(encs), px=px,
               psnr_rgb=round(psnr(sum(e["sse_rgb"] for e in encs),
                                   px * 3), 3),
               psnr_rgba=round(psnr(sum(e["sse_rgba"] for e in encs),
                                    px * 4), 3),
               coding_wall_s=round(sum(e["coding_s"] for e in encs), 3),
               cpu_s=round(sum(e["cpu_s"] for e in encs), 3),
               s_per_mp=round(sum(e["cpu_s"] for e in encs) / px * 1e6, 3),
               payload_bytes=sum(e["payload_bytes"] for e in encs))
    sa = sum(e["sse_alpha"] for e in encs)
    out["psnr_alpha"] = round(psnr(sa, px), 3) if sa else None
    no = sum(e["n_opaque"] for e in encs)
    if no:
        out["psnr_rgb_opaque"] = round(
            psnr(sum(e["sse_rgb_opaque"] for e in encs), no * 3), 3)
    if any("ang_n" in e for e in encs):
        n = sum(e.get("ang_n", 0) for e in encs)
        out["ang_mean"] = round(sum(e.get("ang_sum", 0) for e in encs) / n, 3)
        out["ang_gt5_frac"] = round(
            sum(e.get("ang_gt5", 0) for e in encs) / n, 5)
    return out


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--list", action="store_true")
    args = ap.parse_args(argv)
    WORK.mkdir(parents=True, exist_ok=True)
    assert ASTCENC.exists(), ASTCENC
    ver = subprocess.run([str(ASTCENC), "-v"], capture_output=True,
                         text=True).stdout.strip().splitlines()[0]
    picks = []
    for label, pred, core, extra in strata():
        rec, n = pick(pred)
        picks.append(dict(label=label, rec=rec, stratum_n=n, core=core,
                          extra_blocks=extra))
        print(f"{label}: stratum={n} pick={rec['name']} enum{rec['enum']} "
              f"{rec['w']}x{rec['h']} mips{rec['mips']} "
              f"slices{rec['slices']} chain={rec['chain_bytes']} "
              f"entry={rec['primary']['entry_size']} fnv={rec['fnv']}")
    assert len({p['rec']['sha256'] for p in picks}) == len(picks)
    if args.list:
        return 0
    print(ver)
    load_start = os.getloadavg()
    print("loadavg", load_start)
    print(validate_decoder())
    t_start = time.time()

    # extract + BC-decode mip0 (slice0) for every pick; time both
    for p in picks:
        rec = p["rec"]
        t0 = time.time()
        chain = p35.extract(rec)  # sha256+FNV verified inside
        p["extract_s"] = time.time() - t0
        p["chain"] = chain
        ms = mip_sizes(rec["w"], rec["h"], rec["mips"], rec["enum"])
        assert sum(ms) * rec["slices"] == rec["chain_bytes"]
        p["mip_sizes"] = ms
        t0 = time.time()
        p["mip0"] = decode_bc_np(chain[:ms[0]], rec["w"], rec["h"],
                                 DXGI[rec["enum"]])
        p["bc_decode_mip0_s"] = time.time() - t0
    by_label = {p["label"]: p for p in picks}

    # ---- option variants first (predeclared selection criteria) ----
    variants = {}
    # enum3 alpha: score = opaque-RGB PSNR + alpha PSNR (pooled 2 chains)
    e3v = [by_label["e3 tile 256 mips1"], by_label["e3 diffuse 512 mips"]]
    e3_opts = [(), ("-a", "0"), ("-a", "1"),
               ("-a", "1", "-cw", "1", "1", "1", "4")]
    variants["enum3_alpha"] = {}
    for opts in e3_opts:
        encs = [encode_mip(p["rec"], p["label"], 0, 0, 6, "thorough",
                           "linear", opts, p["mip0"]) for p in e3v]
        pool = pooled(encs)
        pool["score"] = round(pool["psnr_rgb_opaque"] +
                              (pool["psnr_alpha"] or 60), 3)
        variants["enum3_alpha"][" ".join(opts) or "default"] = pool
    best_e3 = max(e3_opts, key=lambda o: variants["enum3_alpha"]
                  [" ".join(o) or "default"]["score"])
    # normal alpha-weight-0: score = -angular mean (pooled 512+1024)
    nv = [by_label["e2 normal 512 mips"], by_label["e2 normal 1024 mips"]]
    variants["normal_cw"] = {}
    for opts in [(), ("-cw", "1", "1", "1", "0")]:
        encs = [encode_mip(p["rec"], p["label"], 0, 0, 6, "thorough",
                           "linear", opts, p["mip0"]) for p in nv]
        variants["normal_cw"][" ".join(opts) or "default"] = pooled(encs)
    best_normal = min([(), ("-cw", "1", "1", "1", "0")],
                      key=lambda o: variants["normal_cw"]
                      [" ".join(o) or "default"]["ang_mean"])
    # BC2/BC3 alpha weighting: score = RGBA PSNR (pooled 512s)
    bv = [by_label["e4 BC2 512"], by_label["e5 diffuse 512 mips"]]
    variants["bc23_alpha"] = {}
    for opts in [(), ("-a", "1")]:
        encs = [encode_mip(p["rec"], p["label"], 0, 0, 4, "thorough",
                           "linear", opts, p["mip0"]) for p in bv]
        variants["bc23_alpha"][" ".join(opts) or "default"] = pooled(encs)
    best_bc23 = max([(), ("-a", "1")],
                    key=lambda o: variants["bc23_alpha"]
                    [" ".join(o) or "default"]["psnr_rgba"])
    chosen = dict(enum3=list(best_e3), normal=list(best_normal),
                  bc23=list(best_bc23), enum2_opaque=[])
    print("chosen opts:", chosen)

    def opts_for(rec):
        if rec["enum"] == 3:
            return best_e3
        if rec["enum"] in (4, 5):
            return best_bc23
        if cls_of(rec) == "normal":
            return best_normal
        return ()

    # ---- main mip0 encodes (4 workers, each astcenc -j1; CPU-time
    # rates are per-child rusage, unaffected by worker count/load) ----
    jobs = []
    for p in picks:
        rec = p["rec"]
        blocks = (4, 5, 6) if p["core"] else \
            tuple(sorted({POLICY_BLOCK[rec["enum"]]} | set(p["extra_blocks"])))
        p["mip0_enc"] = {}
        for b in blocks:
            jobs.append((p, f"{b}x{b}_thorough", b, "thorough"))
        pb = POLICY_BLOCK[rec["enum"]]
        jobs.append((p, f"{pb}x{pb}_medium", pb, "medium"))
    with concurrent.futures.ThreadPoolExecutor(4) as ex:
        futs = {ex.submit(encode_mip, p["rec"], p["label"], 0, 0, b, q,
                          "linear", opts_for(p["rec"]), p["mip0"]): (p, k)
                for p, k, b, q in jobs}
        for f in concurrent.futures.as_completed(futs):
            p, k = futs[f]
            p["mip0_enc"][k] = f.result()

    # ---- sRGB subset (-cs/-ds) at policy block, thorough ----
    srgb = {}
    for label in ("e2 diffuse 1024 mips", "e3 diffuse 1024 mips",
                  "e5 diffuse 1024 mips"):
        p = by_label[label]
        rec = p["rec"]
        e = encode_mip(rec, label, 0, 0, POLICY_BLOCK[rec["enum"]],
                       "thorough", "srgb", opts_for(rec), p["mip0"])
        srgb[label] = pub(e)

    # ---- full-chain policy payloads (manifest prototype) ----
    manifest_entries = []
    blobs = []
    part_jobs = []
    for p in picks:
        rec = p["rec"]
        pb = POLICY_BLOCK[rec["enum"]]
        p["policy_parts"] = [None] * (rec["slices"] * rec["mips"])
        for s in range(rec["slices"]):
            for m in range(rec["mips"]):
                if s == 0 and m == 0:
                    p["policy_parts"][0] = \
                        p["mip0_enc"][f"{pb}x{pb}_thorough"]
                else:
                    mw, mh = max(rec["w"] >> m, 1), max(rec["h"] >> m, 1)
                    start = sum(p["mip_sizes"]) * s + \
                        sum(p["mip_sizes"][:m])
                    data = p["chain"][start:start + p["mip_sizes"][m]]
                    rgba = decode_bc_np(data, mw, mh, DXGI[rec["enum"]])
                    part_jobs.append((p, s, m, pb, rgba))
    with concurrent.futures.ThreadPoolExecutor(4) as ex:
        futs = {ex.submit(encode_mip, p["rec"], p["label"], s, m, pb,
                          "thorough", "linear", opts_for(p["rec"]), rgba):
                (p, s, m) for p, s, m, pb, rgba in part_jobs}
        for f in concurrent.futures.as_completed(futs):
            p, s, m = futs[f]
            p["policy_parts"][s * p["rec"]["mips"] + m] = f.result()
    for p in picks:
        rec = p["rec"]
        pb = POLICY_BLOCK[rec["enum"]]
        parts = p["policy_parts"]
        blob = b"".join(e["payload"] for e in parts)
        expect = astc_bytes(rec["w"], rec["h"], rec["mips"],
                            rec["slices"], pb)
        assert len(blob) == expect, (p["label"], len(blob), expect)
        p["policy_blob"] = blob
        manifest_entries.append(dict(
            label=p["label"], name=rec["name"], fnv=rec["fnv"],
            sha256=rec["sha256"], enum=rec["enum"], cls=cls_of(rec),
            dxgi=DXGI[rec["enum"]], w=rec["w"], h=rec["h"],
            mips=rec["mips"], slices=rec["slices"], block=pb,
            chain_bytes_bc=rec["chain_bytes"], blob_bytes=len(blob),
            blob_sha256=hashlib.sha256(blob).hexdigest()))
        blobs.append(blob)

    # write v1 manifest: header32 + entries32 sorted by fnv + blobs
    order = sorted(range(len(manifest_entries)),
                   key=lambda i: int(manifest_entries[i]["fnv"], 16))
    blob_base = 32 + 32 * len(order)
    blob_base = -(-blob_base // 16) * 16
    offsets = {}
    cur = blob_base
    for i in order:
        offsets[i] = cur
        cur += len(blobs[i])
        cur = -(-cur // 16) * 16  # 16B-align each blob
    total = offsets[order[-1]] + len(blobs[order[-1]])
    buf = bytearray(total)
    struct.pack_into("<8sIIIQI", buf, 0, b"AC4ASTC1", 1, len(order), 32,
                     blob_base, 0)
    for rank, i in enumerate(order):
        e = manifest_entries[i]
        e["blob_off"] = offsets[i]
        struct.pack_into("<QQIHHBBBBHH", buf, 32 + 32 * rank,
                         int(e["fnv"], 16), offsets[i], e["blob_bytes"],
                         e["w"], e["h"], e["mips"], e["slices"],
                         e["block"], e["block"], e["dxgi"], 0)
        buf[offsets[i]:offsets[i] + len(blobs[i])] = blobs[i]
    man_path = ROOT / "build/data/astc_phase37_sample_sidecar.bin"
    man_path.write_bytes(bytes(buf))
    # parse-back verification
    assert buf[:8] == b"AC4ASTC1"
    for rank, i in enumerate(order):
        fnv, off, nb, w, h, mips, slices, bw, bh, dxgi, res = \
            struct.unpack_from("<QQIHHBBBBHH", buf, 32 + 32 * rank)
        assert hashlib.sha256(buf[off:off + nb]).hexdigest() == \
            manifest_entries[i]["blob_sha256"]
        assert nb == astc_bytes(w, h, mips, slices, bw)
    print(f"manifest prototype: {man_path} {total} B, "
          f"{len(order)} entries, blob_base={blob_base}")

    # ---- pooled mip0 results by enum/class/block/quality ----
    groups = {}
    def add_group(name, encs):
        if encs:
            groups[name] = pooled(encs)
    for en in (2, 3, 4, 5):
        for b in (4, 5, 6):
            add_group(f"enum{en}_{b}x{b}_thorough",
                      [p["mip0_enc"][f"{b}x{b}_thorough"] for p in picks
                       if p["rec"]["enum"] == en
                       and f"{b}x{b}_thorough" in p["mip0_enc"]])
        pb = POLICY_BLOCK[en]
        add_group(f"enum{en}_policy_medium",
                  [p["mip0_enc"][f"{pb}x{pb}_medium"] for p in picks
                   if p["rec"]["enum"] == en])
    for c in ("normal", "diffuse", "specular", "other"):
        for b in (4, 5, 6):
            add_group(f"class_{c}_{b}x{b}_thorough",
                      [p["mip0_enc"][f"{b}x{b}_thorough"] for p in picks
                       if cls_of(p["rec"]) == c
                       and f"{b}x{b}_thorough" in p["mip0_enc"]])
    add_group("core_all_policy_thorough",
              [p["mip0_enc"][f"{POLICY_BLOCK[p['rec']['enum']]}x"
                             f"{POLICY_BLOCK[p['rec']['enum']]}_thorough"]
               for p in picks if p["core"]])

    # ---- exact full-set totals + extrapolation ----
    def chain_px(r):
        return r["slices"] * sum(max(r["w"] >> m, 1) * max(r["h"] >> m, 1)
                                 for m in range(r["mips"]))
    bc = [r for r in ENTRIES if r["enum"] in (2, 3, 4, 5)]
    raw = [r for r in ENTRIES if r["enum"] in (0, 7, 8, 9)]
    totals = {}
    for en in (2, 3, 4, 5):
        s = [r for r in bc if r["enum"] == en]
        totals[f"enum{en}"] = dict(
            chains=len(s), bc_bytes=sum(r["chain_bytes"] for r in s),
            px_all_mips=sum(chain_px(r) for r in s),
            subresources=sum(r["mips"] * r["slices"] for r in s),
            astc={f"{b}x{b}": sum(astc_bytes(r["w"], r["h"], r["mips"],
                                             r["slices"], b) for r in s)
                  for b in (4, 5, 6)})
    proxy = sum(totals[f"enum{en}"]["astc"][f"{POLICY_BLOCK[en]}x"
                                             f"{POLICY_BLOCK[en]}"]
                for en in (2, 3, 4, 5))
    normals = [r for r in bc if cls_of(r) == "normal" and r["enum"] == 2]
    align_pad = sum(-(-astc_bytes(r["w"], r["h"], r["mips"], r["slices"],
                                  POLICY_BLOCK[r["enum"]]) // 16) * 16
                    - astc_bytes(r["w"], r["h"], r["mips"], r["slices"],
                                 POLICY_BLOCK[r["enum"]]) for r in bc)
    primaries = {(r["primary"]["forge"], r["primary"]["entry_off"]):
                 r["primary"]["entry_size"] for r in bc}
    size = dict(
        unique_total=len(ENTRIES),
        unique_bytes=sum(r["chain_bytes"] for r in ENTRIES),
        bc_chains=len(bc),
        bc_bytes=sum(r["chain_bytes"] for r in bc),
        bc_px_all_mips=sum(chain_px(r) for r in bc),
        bc_subresources=sum(r["mips"] * r["slices"] for r in bc),
        proxy_astc_bytes=proxy,
        manifest_header_entries_bytes=32 + 32 * len(bc),
        align16_padding_bytes=align_pad,
        sidecar_file_bytes=proxy + 32 + 32 * len(bc) + align_pad,
        raw_keep_chains=len(raw),
        raw_keep_bytes=sum(r["chain_bytes"] for r in raw),
        ship_texture_bytes=proxy + 32 + 32 * len(bc) + align_pad
        + sum(r["chain_bytes"] for r in raw),
        normal5x5_delta_bytes=sum(
            astc_bytes(r["w"], r["h"], r["mips"], r["slices"], 5)
            - astc_bytes(r["w"], r["h"], r["mips"], r["slices"], 6)
            for r in normals),
        bc1_all5x5_bytes=sum(totals[f"enum{en}"]["astc"]["5x5"]
                             for en in (2, 3)),
        bc23_all6x6_bytes=sum(totals[f"enum{en}"]["astc"]["6x6"]
                              for en in (4, 5)),
        bc_distinct_primary_entries=len(primaries),
        bc_primary_entry_bytes=sum(primaries.values()),
        largest_bc_chain_px=max(chain_px(r) for r in bc),
        largest_bc_chain=max(bc, key=chain_px)["name"],
    )
    # timing model: pooled coding s/MP per (enum, policy block, quality)
    def rate(en, quality):
        g = groups[f"enum{en}_policy_{quality}"] if quality == "medium" \
            else groups[f"enum{en}_{POLICY_BLOCK[en]}x"
                        f"{POLICY_BLOCK[en]}_thorough"]
        return g["s_per_mp"]
    timing = {}
    for quality in ("thorough", "medium"):
        per = {f"enum{en}": dict(
            s_per_mp=rate(en, quality),
            core_s=round(totals[f"enum{en}"]["px_all_mips"] / 1e6
                         * rate(en, quality), 1)) for en in (2, 3, 4, 5)}
        core_s = sum(v["core_s"] for v in per.values())
        timing[quality] = dict(per_enum=per, core_s=round(core_s, 1),
                               core_h=round(core_s / 3600, 3),
                               parallel_ideal_h={str(n): round(
                                   core_s / n / 3600, 3)
                                   for n in (1, 2, 4, 8, 16)})
    # per-subresource process/PNG overhead from full-chain small mips
    small = [e for p in picks for e in p["policy_parts"] if e["px"] <= 4096]
    overhead = sorted(e["cpu_s"] for e in small)
    bc_dec_px = sum(p["rec"]["w"] * p["rec"]["h"] for p in picks)
    bc_dec_s = sum(p["bc_decode_mip0_s"] for p in picks)
    timing["overhead"] = dict(
        small_mip_encodes=len(small),
        median_small_mip_cpu_s=round(overhead[len(overhead) // 2], 4)
        if overhead else None,
        full_subresources=size["bc_subresources"],
        est_spawn_png_overhead_cpu_s=round(
            overhead[len(overhead) // 2] * size["bc_subresources"], 1)
        if overhead else None,
        bc_decode_np_mp_per_s=round(bc_dec_px / bc_dec_s / 1e6, 2),
        bc_decode_full_est_s=round(size["bc_px_all_mips"] /
                                   (bc_dec_px / bc_dec_s), 1),
        sample_extract_s=round(sum(p["extract_s"] for p in picks), 2),
        sample_chains=len(picks))

    result = dict(
        loadavg_start=load_start, loadavg_end=os.getloadavg(),
        astcenc=ver, decoder_validation=validate_decoder(),
        chosen_opts=chosen, variants=variants, groups=groups,
        srgb_subset=srgb, totals_by_enum=totals, size=size,
        timing=timing,
        sample=[dict(label=p["label"], stratum_n=p["stratum_n"],
                     core=p["core"], name=p["rec"]["name"],
                     enum=p["rec"]["enum"], cls=cls_of(p["rec"]),
                     w=p["rec"]["w"], h=p["rec"]["h"],
                     mips=p["rec"]["mips"], slices=p["rec"]["slices"],
                     fnv=p["rec"]["fnv"], sha256=p["rec"]["sha256"],
                     chain_bytes_bc=p["rec"]["chain_bytes"],
                     extract_s=round(p["extract_s"], 3),
                     mip0_enc={k: pub(v) for k, v in p["mip0_enc"].items()},
                     policy_blob_bytes=len(p["policy_blob"]))
                for p in picks],
        manifest=dict(file=str(man_path.relative_to(ROOT)),
                      bytes=total, entries=sorted(
                          manifest_entries,
                          key=lambda e: int(e["fnv"], 16))),
        encodes_total=_stats["encodes"],
        elapsed_s=round(time.time() - t_start, 1))
    out = ROOT / "build/data/astc_phase37.json"
    out.write_text(json.dumps(result, indent=1))
    print(json.dumps({k: result[k] for k in
                      ("chosen_opts", "groups", "size", "timing")},
                     indent=1))
    print(f"wrote {out} encodes={_stats['encodes']} "
          f"elapsed={result['elapsed_s']}s")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
