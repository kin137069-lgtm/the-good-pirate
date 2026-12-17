#!/usr/bin/env python3
"""AC4 ASTC phase38 track A: FULL resumable BC->ASTC transcode.

Decision (fixed): astcenc 5.7.1 (tools/astcenc/bin/astcenc-avx2),
-medium, -cl linear; enum2/enum3 BC1 -> ASTC 6x6, enum4 BC2 /
enum5 BC3 -> ASTC 4x4; enum3 alpha-preserving = phase37 chosen
default options (no -a: -a discards transparent-area RGB; default
measured zero alpha-class flips at 6x6, phase37_astc.md). Other
options exactly phase37 chosen_opts: enum2 normal-class chains
-cw 1 1 1 0, everything else default. Raw enum0/7/8/9 keep-raw,
not in sidecar.

All 10,279 unique BC chains from build/data/
astc_stageb_enumeration.json (stage-B; sidecar index v2 in
astc_sidecar_index.json is the stage-A subset + stage_b summary).
Each chain: range-extract from primary forge entry (only chunks
overlapping the chain are LZO-decoded, every such chunk Adler32
verified; whole chain sha256 + project FNV verified), BC-decode
each subresource with tools/astc_bc_tga.c (byte-identical to
phase37 numpy decoder, selftested) to uncompressed TGA32, encode
astcenc -j1, strip 16 B .astc header, append tight payload
slice-major/mip-minor to per-chain blob.

Resumable/atomic: build/data/astc_phase38/blobs/<fnv>.blob +
meta/<fnv>.json, both tmp-write + fsync + rename; a chain counts
done only if meta parses, policy fields match, and blob size is
exact. Rerunning skips done chains. Sidecar assembly (v1 format,
src/metal/astc_sidecar.h) streams blobs sorted by fnv, verifying
each blob sha256 against meta, tmp + rename; assembling a partial
subset yields a valid v1 sidecar for that subset. Local only:
build/ is gitignored, nothing derived is published.

Storage guard: workspace du checked at start and every 900 s
(du over 72 GB itself takes ~20 s; headroom to 95 GB is large);
transcode stops (pool terminated, partial sidecar assembled) if
workspace exceeds 95 GB. Nothing is ever deleted by this tool
(per-worker /tmp TGA/.astc intermediates are overwritten).

Usage:
  astc_phase38.py --selftest
  astc_phase38.py [--workers 3] [--limit N] [--no-assemble]
  astc_phase38.py --assemble-only | --verify | --psnr-sample
Outputs: build/data/astc_phase38/{blobs,meta,progress.log},
  build/data/astc_phase38_sidecar.bin (3,008,806,832 B when full),
  build/data/astc_phase38_manifest.json,
  build/data/astc_phase38.json (run summary / PSNR sample)
"""
import argparse, collections, hashlib, json, math, mmap, os, re
import resource, struct, subprocess, sys, time, zlib
import ctypes
import multiprocessing as mp
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GD = ROOT / "game/Assassin's Creed IV Black Flag"
sys.path.insert(0, str(ROOT / "tools"))
from astc_enumerate import mip_sizes, astc_bytes, PAT      # noqa: E402
from astc_sidecar import fnv                               # noqa: E402

ASTCENC = ROOT / "tools/astcenc/bin/astcenc-avx2"
OUT = ROOT / "build/data/astc_phase38"
BLOBS, META = OUT / "blobs", OUT / "meta"
SIDECAR = ROOT / "build/data/astc_phase38_sidecar.bin"
MANIFEST = ROOT / "build/data/astc_phase38_manifest.json"
SUMMARY = ROOT / "build/data/astc_phase38.json"
LOG = OUT / "progress.log"
HELPER = OUT / "astc_bc_tga"
DXGI = {2: 71, 3: 71, 4: 74, 5: 77}
BLOCK = {2: 6, 3: 6, 4: 4, 5: 4}
QUALITY = "medium"
STORAGE_STOP = 95_000_000_000

_lzo = ctypes.CDLL("liblzo2.so.2").lzo1x_decompress_safe
_lzo.argtypes = [ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p,
                 ctypes.POINTER(ctypes.c_size_t), ctypes.c_void_p]
_lzo.restype = ctypes.c_int


def cls_of(rec):
    n = rec["name"].lower()
    for c in ("normal", "diffuse", "specular", "mask"):
        if c in n:
            return c
    return "other"


def opts_for(rec):
    # phase37 chosen_opts exactly; enum3 default = alpha-preserving
    if rec["enum"] == 2 and cls_of(rec) == "normal":
        return ["-cw", "1", "1", "1", "0"]
    return []


def chain_px(rec):
    return rec["slices"] * sum(max(rec["w"] >> m, 1) *
                                max(rec["h"] >> m, 1)
                                for m in range(rec["mips"]))


def load_bc():
    enum = json.load(open(ROOT / "build/data/astc_stageb_enumeration.json"))
    bc = [r for r in enum["entries"] if r["enum"] in (2, 3, 4, 5)]
    assert len(bc) == 10279, len(bc)
    assert len({r["fnv"] for r in bc}) == 10279
    assert sum(r["chain_bytes"] for r in bc) == 3278144192
    assert sum(astc_bytes(r["w"], r["h"], r["mips"], r["slices"],
                          BLOCK[r["enum"]]) for r in bc) == 3008477872
    return bc


def ensure_helper():
    OUT.mkdir(parents=True, exist_ok=True)
    src = ROOT / "tools/astc_bc_tga.c"
    if not HELPER.exists() or HELPER.stat().st_mtime < src.stat().st_mtime:
        tmp = OUT / f".astc_bc_tga.tmp{os.getpid()}"
        subprocess.run(["cc", "-O2", "-o", str(tmp), str(src)],
                       check=True)
        os.replace(tmp, HELPER)
    return HELPER


# ---- range extraction from primary forge entry ----
_mm = {}
_chunk_cache = {}


def forge_mm(name):
    if name not in _mm:
        f = open(GD / name, "rb")
        _mm[name] = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
    return _mm[name]


def entry_chunks(rec):
    """[(logical_off, logical_len, src_file_off, comp_len, adler)].
    Section/table offsets asserted against enumeration primary."""
    p = rec["primary"]
    key = (p["forge"], p["entry_off"])
    if key in _chunk_cache:
        return _chunk_cache[key]
    m = forge_mm(p["forge"])
    base, esz = p["entry_off"], p["entry_size"]
    dep = struct.unpack_from("<I", m, base)[0]
    assert m[base + dep + 4:base + dep + 19] == PAT, rec["name"]
    c = struct.unpack_from("<H", m, base + dep + 23)[0]
    tab = dep + 44 + c
    if m[base + tab - 15:base + tab] == PAT:
        sections = [(tab, esz)]
        assert tab == p["chunk_table_off"] and \
            p["chunk_table2_off"] is None, rec["name"]
    else:
        tab1 = dep + 19
        cnt1 = struct.unpack_from("<H", m, base + tab1)[0]
        pairs1 = [struct.unpack_from("<HH", m, base + tab1 + 2 + 4 * i)
                  for i in range(cnt1)]
        end1 = tab1 + 2 + 4 * cnt1 + sum(cc for _, cc in pairs1) + 4 * cnt1
        assert m[base + end1:base + end1 + 15] == PAT, rec["name"]
        sections = [(tab1, end1), (end1 + 15, esz)]
        assert tab1 == p["chunk_table_off"] and \
            end1 + 15 == p["chunk_table2_off"], rec["name"]
    chunks, logical_off = [], 0
    for tab, end in sections:
        cnt = struct.unpack_from("<H", m, base + tab)[0]
        pairs = [struct.unpack_from("<HH", m, base + tab + 2 + 4 * i)
                 for i in range(cnt)]
        assert all(0 < cc <= d <= 32768 for d, cc in pairs)
        assert tab + 2 + 4 * cnt + sum(cc for _, cc in pairs) + \
            4 * cnt == end, (rec["name"], tab, end)
        pos = tab + 2 + 4 * cnt
        for d, cc in pairs:
            adler = struct.unpack_from("<I", m, base + pos)[0]
            chunks.append((logical_off, d, base + pos + 4, cc, adler))
            logical_off += d
            pos += 4 + cc
    if len(_chunk_cache) > 8:
        _chunk_cache.clear()
    _chunk_cache[key] = (p["forge"], chunks, logical_off)
    return _chunk_cache[key]


def extract(rec):
    """Verified tight BC chain bytes; only overlapping chunks decoded."""
    p = rec["primary"]
    forge, chunks, logical_len = entry_chunks(rec)
    m = forge_mm(forge)
    start, length = p["dec_mip0_off"], rec["chain_bytes"]
    assert 0 <= start and start + length <= logical_len, rec["name"]
    out = bytearray()
    for loff, d, foff, cc, adler in chunks:
        if loff + d <= start or loff >= start + length:
            continue
        src = bytes(m[foff:foff + cc])
        assert zlib.adler32(src, 0) & 0xFFFFFFFF == adler, rec["name"]
        if cc == d:
            dec = src
        else:
            buf = ctypes.create_string_buffer(d)
            ol = ctypes.c_size_t(d)
            rc = _lzo(src, cc, buf, ctypes.byref(ol), None)
            assert rc == 0 and ol.value == d, (rec["name"], rc)
            dec = buf.raw
        s = max(start - loff, 0)
        e = min(start + length - loff, d)
        out += dec[s:e]
    chain = bytes(out)
    assert len(chain) == length, rec["name"]
    assert hashlib.sha256(chain).hexdigest() == rec["sha256"], rec["name"]
    assert f"{fnv(chain):016x}" == rec["fnv"], rec["name"]
    return chain


# ---- per-chain transcode (worker) ----
def child_cpu():
    r = resource.getrusage(resource.RUSAGE_CHILDREN)
    return r.ru_utime + r.ru_stime


def meta_valid(rec):
    mp_ = META / f"{rec['fnv']}.json"
    bp = BLOBS / f"{rec['fnv']}.blob"
    if not mp_.exists() or not bp.exists():
        return None
    try:
        meta = json.loads(mp_.read_text())
    except Exception:
        return None
    expect = astc_bytes(rec["w"], rec["h"], rec["mips"], rec["slices"],
                        BLOCK[rec["enum"]])
    if (meta.get("fnv") == rec["fnv"] and
            meta.get("chain_sha256") == rec["sha256"] and
            meta.get("quality") == QUALITY and
            meta.get("block") == BLOCK[rec["enum"]] and
            meta.get("opts") == opts_for(rec) and
            meta.get("blob_bytes") == expect and
            bp.stat().st_size == expect):
        return meta
    return None


def transcode(rec):
    t0 = time.time()
    try:
        done = meta_valid(rec)
        if done:
            return dict(fnv=rec["fnv"], status="skipped",
                        px=chain_px(rec), blob_bytes=done["blob_bytes"],
                        encode_cpu_s=0.0)
        chain = extract(rec)
        block = BLOCK[rec["enum"]]
        opts = opts_for(rec)
        ms = mip_sizes(rec["w"], rec["h"], rec["mips"], rec["enum"])
        assert sum(ms) * rec["slices"] == rec["chain_bytes"]
        work = Path(f"/tmp/ac4astc38-{os.getpid()}")
        work.mkdir(parents=True, exist_ok=True)
        tga, astc = work / "in.tga", work / "out.astc"
        blob_tmp = BLOBS / f".tmp-{rec['fnv']}-{os.getpid()}"
        blob_hash = hashlib.sha256()
        blob_bytes = 0
        enc_cpu = dec_cpu = coding_s = 0.0
        subs = 0
        with open(blob_tmp, "wb") as bf:
            for s in range(rec["slices"]):
                for mip in range(rec["mips"]):
                    mw = max(rec["w"] >> mip, 1)
                    mh = max(rec["h"] >> mip, 1)
                    start = sum(ms) * s + sum(ms[:mip])
                    data = chain[start:start + ms[mip]]
                    c0 = child_cpu()
                    r = subprocess.run(
                        [str(HELPER), str(DXGI[rec["enum"]]), str(mw),
                         str(mh), str(tga)], input=data,
                        capture_output=True)
                    dec_cpu += child_cpu() - c0
                    assert r.returncode == 0, (rec["name"], s, mip,
                                               r.stderr[:200])
                    c0 = child_cpu()
                    r = subprocess.run(
                        [str(ASTCENC), "-cl", str(tga), str(astc),
                         f"{block}x{block}", f"-{QUALITY}", "-j", "1"] +
                        opts, capture_output=True, text=True)
                    enc_cpu += child_cpu() - c0
                    assert r.returncode == 0, (rec["name"], s, mip,
                                               r.stdout[-500:],
                                               r.stderr[-500:])
                    mm_ = re.search(r"Coding time:\s+([\d.]+) s", r.stdout)
                    coding_s += float(mm_.group(1)) if mm_ else 0.0
                    raw = astc.read_bytes()
                    assert raw[:4] == bytes([0x13, 0xAB, 0xA1, 0x5C])
                    assert raw[4] == block and raw[5] == block and \
                        raw[6] == 1
                    dims = tuple(int.from_bytes(raw[7 + 3 * i:10 + 3 * i],
                                                "little")
                                 for i in range(3))
                    assert dims == (mw, mh, 1), (rec["name"], dims, mw, mh)
                    payload = raw[16:]
                    expect = (-(-mw // block)) * (-(-mh // block)) * 16
                    assert len(payload) == expect, (rec["name"], s, mip)
                    bf.write(payload)
                    blob_hash.update(payload)
                    blob_bytes += len(payload)
                    subs += 1
            bf.flush()
            os.fsync(bf.fileno())
        expect_total = astc_bytes(rec["w"], rec["h"], rec["mips"],
                                  rec["slices"], block)
        assert blob_bytes == expect_total, (rec["name"], blob_bytes)
        os.replace(blob_tmp, BLOBS / f"{rec['fnv']}.blob")
        meta = dict(
            fnv=rec["fnv"], name=rec["name"], names=rec.get("names"),
            enum=rec["enum"], cls=cls_of(rec), dxgi=DXGI[rec["enum"]],
            w=rec["w"], h=rec["h"], mips=rec["mips"],
            slices=rec["slices"], block=block, quality=QUALITY,
            profile="linear", opts=opts,
            encoder="astcenc v5.7.1 avx2",
            chain_bytes=rec["chain_bytes"],
            chain_sha256=rec["sha256"], blob_bytes=blob_bytes,
            blob_sha256=blob_hash.hexdigest(), px=chain_px(rec),
            subresources=subs, encode_cpu_s=round(enc_cpu, 4),
            coding_wall_s=round(coding_s, 4),
            bc_decode_cpu_s=round(dec_cpu, 4),
            wall_s=round(time.time() - t0, 4),
            primary=rec["primary"], locations=rec.get("locations"),
            completed_at=time.strftime("%Y-%m-%dT%H:%M:%SZ",
                                       time.gmtime()))
        meta_tmp = META / f".tmp-{rec['fnv']}-{os.getpid()}.json"
        with open(meta_tmp, "w") as fh:
            fh.write(json.dumps(meta, indent=1, sort_keys=True))
            fh.flush()
            os.fsync(fh.fileno())
        os.replace(meta_tmp, META / f"{rec['fnv']}.json")
        return dict(fnv=rec["fnv"], status="done", px=chain_px(rec),
                    blob_bytes=blob_bytes, encode_cpu_s=enc_cpu,
                    wall_s=time.time() - t0)
    except Exception as e:  # resumable: rerun retries this chain
        return dict(fnv=rec["fnv"], status="error", px=chain_px(rec),
                    error=f"{type(e).__name__}: {e}"[:1000],
                    wall_s=time.time() - t0)


def scan_done(bc):
    done = {}
    for rec in bc:
        meta = meta_valid(rec)
        if meta:
            done[rec["fnv"]] = meta
    return done


def workspace_bytes():
    r = subprocess.run(["du", "-sb", str(ROOT.parents[1] / "workspace")],
                       capture_output=True, text=True)
    return int(r.stdout.split()[0])


def log_line(msg):
    line = f"{time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime())} {msg}"
    print(line, flush=True)
    with open(LOG, "a") as fh:
        fh.write(line + "\n")


def ordered(bc):
    sample_fnvs = []
    p37 = ROOT / "build/data/astc_phase37.json"
    if p37.exists():
        sample_fnvs = [s["fnv"] for s in
                       json.load(open(p37)).get("sample", [])]
    rank = {f: i for i, f in enumerate(sample_fnvs)}
    return sorted(bc, key=lambda r: (0, rank[r["fnv"]])
                  if r["fnv"] in rank else (1, -chain_px(r), r["fnv"]))


def run_transcode(bc, workers, limit):
    BLOBS.mkdir(parents=True, exist_ok=True)
    META.mkdir(parents=True, exist_ok=True)
    ensure_helper()
    ws0 = workspace_bytes()
    projected = ws0 + 3008477872 + 3008806832
    log_line(f"start workers={workers} workspace={ws0} "
             f"projected_with_blobs_sidecar<={projected} "
             f"stop>{STORAGE_STOP} loadavg={os.getloadavg()}")
    if ws0 > STORAGE_STOP:
        log_line("STOP storage guard at start")
        return dict(stopped_storage=True, workspace_start=ws0)
    done0 = scan_done(bc)
    todo = [r for r in ordered(bc) if r["fnv"] not in done0]
    if limit:
        todo = todo[:limit]
    total_px = sum(chain_px(r) for r in bc)
    done_px0 = sum(chain_px(r) for r in bc if r["fnv"] in done0)
    log_line(f"already_done={len(done0)}/10279 todo={len(todo)} "
             f"done_px={done_px0}/{total_px}")
    t0 = time.time()
    n_done = n_err = 0
    px_run = blob_run = 0
    enc_cpu = 0.0
    errors = []
    last_log = last_du = time.time()
    stopped = False
    with mp.Pool(workers) as pool:
        try:
            for res in pool.imap_unordered(transcode, todo, chunksize=1):
                if res["status"] == "done":
                    n_done += 1
                    px_run += res["px"]
                    blob_run += res["blob_bytes"]
                    enc_cpu += res["encode_cpu_s"]
                elif res["status"] == "error":
                    n_err += 1
                    errors.append(res)
                    log_line(f"ERROR {res['fnv']} {res['error']}")
                now = time.time()
                if now - last_du >= 900:
                    last_du = now
                    ws = workspace_bytes()
                    log_line(f"storage workspace={ws}")
                    if ws > STORAGE_STOP:
                        log_line("STOP storage guard >95GB, terminating")
                        pool.terminate()
                        stopped = True
                        break
                if now - last_log >= 30 or n_done + n_err == len(todo):
                    last_log = now
                    el = now - t0
                    rate = px_run / el if el else 0
                    remain_px = total_px - done_px0 - px_run
                    eta = remain_px / rate if rate else None
                    log_line(
                        f"progress run_done={n_done} errors={n_err} "
                        f"total_done~{len(done0) + n_done}/10279 "
                        f"px_run={px_run} blob_run={blob_run} "
                        f"elapsed_s={el:.1f} px_per_s={rate:.0f} "
                        f"enc_cpu_s={enc_cpu:.1f} "
                        f"eta_remaining_s={eta:.0f}" if eta else
                        f"progress run_done={n_done} errors={n_err}")
        except KeyboardInterrupt:
            pool.terminate()
            log_line("interrupted; partial state resumable")
            stopped = True
    el = time.time() - t0
    summary = dict(
        workers=workers, limit=limit, already_done=len(done0),
        run_done=n_done, errors=n_err, error_list=errors[:50],
        px_run=px_run, blob_bytes_run=blob_run,
        encode_cpu_s=round(enc_cpu, 2), elapsed_s=round(el, 2),
        px_per_s=round(px_run / el, 1) if el else None,
        stopped_storage=stopped, workspace_start=ws0,
        loadavg_end=os.getloadavg())
    done_now = scan_done(bc)
    summary["total_done"] = len(done_now)
    summary["total_blob_bytes"] = sum(m["blob_bytes"]
                                      for m in done_now.values())
    remain_px = total_px - sum(m["px"] for m in done_now.values())
    summary["remaining_chains"] = 10279 - len(done_now)
    summary["remaining_px"] = remain_px
    if px_run and el:
        summary["eta_remaining_s_at_run_rate"] = round(
            remain_px / (px_run / el), 1)
    log_line(f"run_end {json.dumps(summary)}")
    return summary


def assemble(bc):
    """Valid v1 sidecar for completed subset; verifies blob hashes."""
    done = scan_done(bc)
    recs = {r["fnv"]: r for r in bc}
    entries = sorted(done.values(), key=lambda m: int(m["fnv"], 16))
    blob_base = -(-(32 + 32 * len(entries)) // 16) * 16
    offsets, cur = {}, blob_base
    for m in entries:
        offsets[m["fnv"]] = cur
        cur += m["blob_bytes"]  # multiple of 16, no padding
    total = cur if entries else blob_base
    tmp = SIDECAR.with_suffix(f".bin.tmp{os.getpid()}")
    with open(tmp, "wb") as out:
        hdr = bytearray(blob_base)
        struct.pack_into("<8sIIIQI", hdr, 0, b"AC4ASTC1", 1,
                         len(entries), 32, blob_base, 0)
        for rank, m in enumerate(entries):
            struct.pack_into("<QQIHHBBBBHH", hdr, 32 + 32 * rank,
                             int(m["fnv"], 16), offsets[m["fnv"]],
                             m["blob_bytes"], m["w"], m["h"], m["mips"],
                             m["slices"], m["block"], m["block"],
                             m["dxgi"], 0)
        out.write(hdr)
        for m in entries:
            h = hashlib.sha256()
            n = 0
            with open(BLOBS / f"{m['fnv']}.blob", "rb") as bf:
                while True:
                    chunk = bf.read(1 << 20)
                    if not chunk:
                        break
                    h.update(chunk)
                    out.write(chunk)
                    n += len(chunk)
            assert n == m["blob_bytes"], m["fnv"]
            assert h.hexdigest() == m["blob_sha256"], m["fnv"]
        out.flush()
        os.fsync(out.fileno())
    assert tmp.stat().st_size == total
    os.replace(tmp, SIDECAR)
    manifest = dict(
        format="AC4ASTC1 v1 (src/metal/astc_sidecar.h)",
        complete=len(entries) == 10279, count=len(entries),
        total_bc_chains=10279, sidecar_file=str(SIDECAR.relative_to(ROOT)),
        sidecar_bytes=total, blob_base=blob_base,
        blob_bytes=sum(m["blob_bytes"] for m in entries),
        policy=dict(quality=QUALITY, profile="linear",
                    block={"enum2": "6x6", "enum3": "6x6",
                           "enum4": "4x4", "enum5": "4x4"},
                    enum3="alpha-preserving default opts (no -a)",
                    normal_enum2_opts=["-cw", "1", "1", "1", "0"],
                    encoder="astcenc v5.7.1 avx2 -j1"),
        by_enum={str(en): dict(
            chains=sum(1 for m in entries if m["enum"] == en),
            blob_bytes=sum(m["blob_bytes"] for m in entries
                           if m["enum"] == en))
            for en in (2, 3, 4, 5)},
        entries=[dict(m, blob_off=offsets[m["fnv"]],
                      name=recs[m["fnv"]]["name"]) for m in entries])
    mtmp = MANIFEST.with_suffix(f".json.tmp{os.getpid()}")
    mtmp.write_text(json.dumps(manifest, indent=1, sort_keys=True))
    os.replace(mtmp, MANIFEST)
    log_line(f"assembled count={len(entries)} complete="
             f"{manifest['complete']} sidecar_bytes={total} "
             f"blob_bytes={manifest['blob_bytes']}")
    return manifest


def verify(bc):
    manifest = json.load(open(MANIFEST))
    data_size = SIDECAR.stat().st_size
    assert data_size == manifest["sidecar_bytes"]
    with open(SIDECAR, "rb") as fh:
        hdr = fh.read(32)
        magic, ver, count, ebytes, blob_base, flags = struct.unpack(
            "<8sIIIQI", hdr)
        assert magic == b"AC4ASTC1" and ver == 1 and ebytes == 32
        assert count == manifest["count"] and flags == 0
        assert blob_base == manifest["blob_base"]
        raw_entries = fh.read(32 * count)
        prev_fnv = -1
        checked = 0
        for rank in range(count):
            fnv_v, off, nb, w, h, mips, slices, bw, bh, dxgi, res = \
                struct.unpack_from("<QQIHHBBBBHH", raw_entries, 32 * rank)
            assert fnv_v > prev_fnv, "fnv not strictly ascending"
            prev_fnv = fnv_v
            assert off % 16 == 0 and off >= blob_base
            assert bw == bh and bw in (4, 6) and res == 0
            assert nb == astc_bytes(w, h, mips, slices, bw)
            m = manifest["entries"][rank]
            assert f"{fnv_v:016x}" == m["fnv"] and off == m["blob_off"]
            fh.seek(off)
            blob = fh.read(nb)
            assert len(blob) == nb
            assert hashlib.sha256(blob).hexdigest() == m["blob_sha256"]
            checked += 1
    result = dict(sidecar_bytes=data_size, count=count,
                  complete=manifest["complete"], entries_checked=checked,
                  blob_bytes=manifest["blob_bytes"],
                  sha256_sidecar=None)
    h = hashlib.sha256()
    with open(SIDECAR, "rb") as fh:
        while True:
            chunk = fh.read(1 << 22)
            if not chunk:
                break
            h.update(chunk)
    result["sha256_sidecar"] = h.hexdigest()
    print(json.dumps(result, indent=1))
    return result


def psnr_of(sse, n):
    if n == 0:
        return None
    if sse == 0:
        return float("inf")
    return 10 * math.log10(255 ** 2 / (sse / n))


def psnr_sample(bc):
    """Mip0 PSNR vs BC decode for phase37's 22 sample chains,
    decoded from the phase38 medium blobs (astcenc -dl)."""
    import numpy as np
    ensure_helper()
    recs = {r["fnv"]: r for r in bc}
    p37 = json.load(open(ROOT / "build/data/astc_phase37.json"))
    work = Path("/tmp/ac4astc38-psnr")
    work.mkdir(parents=True, exist_ok=True)
    rows = []
    for s in p37["sample"]:
        rec = recs[s["fnv"]]
        meta = meta_valid(rec)
        assert meta, f"sample chain not transcoded {s['label']}"
        chain = extract(rec)
        ms = mip_sizes(rec["w"], rec["h"], rec["mips"], rec["enum"])
        r = subprocess.run([str(HELPER), "--rgba", str(DXGI[rec["enum"]]),
                            str(rec["w"]), str(rec["h"]), "-"],
                           input=chain[:ms[0]], capture_output=True)
        assert r.returncode == 0
        src = np.frombuffer(r.stdout, np.uint8).reshape(
            rec["h"], rec["w"], 4).astype(np.float64)
        block = BLOCK[rec["enum"]]
        mip0_bytes = (-(-rec["w"] // block)) * (-(-rec["h"] // block)) * 16
        blob = (BLOBS / f"{rec['fnv']}.blob").read_bytes()[:mip0_bytes]
        astc_path = work / "mip0.astc"
        hdr = bytearray(16)
        hdr[:4] = bytes([0x13, 0xAB, 0xA1, 0x5C])
        hdr[4] = hdr[5] = block
        hdr[6] = 1
        for i, dim in enumerate((rec["w"], rec["h"], 1)):
            hdr[7 + 3 * i:10 + 3 * i] = dim.to_bytes(3, "little")
        astc_path.write_bytes(bytes(hdr) + blob)
        # astcenc -dl writes RLE TGA; PNG decode is the phase37 path
        from PIL import Image
        png_path = work / "dec.png"
        r = subprocess.run([str(ASTCENC), "-dl", str(astc_path),
                            str(png_path)], capture_output=True, text=True)
        assert r.returncode == 0, r.stdout + r.stderr
        got = np.asarray(Image.open(png_path).convert("RGBA")).astype(
            np.float64)
        assert got.shape == src.shape, (got.shape, src.shape)
        d = src - got
        opaque = src[:, :, 3] == 255
        row = dict(label=s["label"], name=rec["name"], enum=rec["enum"],
                   cls=cls_of(rec), w=rec["w"], h=rec["h"], block=block,
                   px=rec["w"] * rec["h"],
                   sse_rgb=float((d[:, :, :3] ** 2).sum()),
                   sse_rgba=float((d ** 2).sum()),
                   sse_alpha=float((d[:, :, 3] ** 2).sum()),
                   sse_rgb_opaque=float(
                       (d[:, :, :3][opaque] ** 2).sum()),
                   n_opaque=int(opaque.sum()),
                   alpha_class_flip=int(
                       ((src[:, :, 3] < 128) !=
                        (got[:, :, 3] < 128)).sum()))
        if cls_of(rec) == "normal":
            def nrm(x):
                v = x[:, :, :3] / 127.5 - 1.0
                return v, np.linalg.norm(v, axis=-1)
            va, la = nrm(src)
            vb, lb = nrm(got)
            valid = (la >= 0.5) & (lb >= 0.5)
            cos = np.clip((va[valid] * vb[valid]).sum(-1) /
                          (la[valid] * lb[valid]), -1, 1)
            ang = np.degrees(np.arccos(cos))
            row.update(ang_n=int(valid.sum()),
                       ang_sum=float(ang.sum()),
                       ang_gt5=int((ang > 5).sum()))
        for k, n in (("psnr_rgb", row["px"] * 3),
                     ("psnr_rgba", row["px"] * 4),
                     ("psnr_alpha", row["px"])):
            sse = row["sse_" + k.split("_", 1)[1]]
            row[k] = round(psnr_of(sse, n), 3) if sse else None
        rows.append(row)
        print(f"{row['label']}: enum{row['enum']} {block}x{block} "
              f"medium psnr_rgb={row['psnr_rgb']} "
              f"rgba={row['psnr_rgba']} alpha={row['psnr_alpha']} "
              f"flips={row['alpha_class_flip']}")
    pooled = {}
    for en in (2, 3, 4, 5):
        sel = [r for r in rows if r["enum"] == en]
        px = sum(r["px"] for r in sel)
        pooled[f"enum{en}"] = dict(
            chains=len(sel), px=px,
            psnr_rgb=round(psnr_of(sum(r["sse_rgb"] for r in sel),
                                   px * 3), 3),
            psnr_rgba=round(psnr_of(sum(r["sse_rgba"] for r in sel),
                                    px * 4), 3),
            psnr_alpha=(round(psnr_of(sum(r["sse_alpha"] for r in sel),
                                      px), 3)
                        if sum(r["sse_alpha"] for r in sel) else None),
            alpha_class_flip=sum(r["alpha_class_flip"] for r in sel),
            phase37_medium_group=p37["groups"].get(
                f"enum{en}_policy_medium"))
    normals = [r for r in rows if "ang_n" in r]
    if normals:
        n = sum(r["ang_n"] for r in normals)
        pooled["normal_angular"] = dict(
            chains=len(normals), n=n,
            mean_deg=round(sum(r["ang_sum"] for r in normals) / n, 3),
            gt5_frac=round(sum(r["ang_gt5"] for r in normals) / n, 5))
    result = dict(sample="phase37 22 chains, mip0, medium blobs",
                  pooled=pooled, rows=rows)
    return result


def selftest(bc):
    import numpy as np
    from PIL import Image
    from astc_phase37 import decode_bc_np
    ensure_helper()
    rng = np.random.default_rng(38)
    for fmt in (71, 74, 77):
        for (w, h) in ((16, 16), (13, 7), (4, 4), (1, 1), (32, 1),
                       (64, 48)):
            bb = 8 if fmt == 71 else 16
            data = rng.integers(0, 256, -(-w // 4) * -(-h // 4) * bb,
                                dtype=np.uint8).tobytes()
            r = subprocess.run([str(HELPER), "--rgba", str(fmt), str(w),
                                str(h), "-"], input=data,
                               capture_output=True)
            assert r.returncode == 0, r.stderr
            got = np.frombuffer(r.stdout, np.uint8).reshape(h, w, 4)
            assert np.array_equal(got, decode_bc_np(data, w, h, fmt)), \
                (fmt, w, h)
    print("BC C decoder == numpy decoder (71/74/77, 6 sizes)")
    # extraction: sample chains + two-section + largest-entry chain
    recs = {r["fnv"]: r for r in bc}
    p37 = json.load(open(ROOT / "build/data/astc_phase37.json"))
    picks = [recs[s["fnv"]] for s in p37["sample"]]
    picks.append(next(r for r in bc if r["primary"]["chunk_table2_off"]))
    picks.append(max(bc, key=lambda r: r["primary"]["entry_size"]))
    for rec in picks:
        extract(rec)  # sha256+FNV asserted inside
    print(f"range extraction sha/FNV ok on {len(picks)} chains "
          f"(incl two-section + 394MB-entry chain)")
    # TGA input == PNG input payload identity, medium, policy opts
    work = Path("/tmp/ac4astc38-selftest")
    work.mkdir(parents=True, exist_ok=True)
    tested = 0
    for s in p37["sample"]:
        rec = recs[s["fnv"]]
        if rec["w"] > 512:
            continue
        chain = extract(rec)
        ms = mip_sizes(rec["w"], rec["h"], rec["mips"], rec["enum"])
        rgba = decode_bc_np(chain[:ms[0]], rec["w"], rec["h"],
                            DXGI[rec["enum"]])
        png = work / "in.png"
        Image.fromarray(rgba, "RGBA").save(png, compress_level=1)
        tga = work / "in.tga"
        r = subprocess.run([str(HELPER), str(DXGI[rec["enum"]]),
                            str(rec["w"]), str(rec["h"]), str(tga)],
                           input=chain[:ms[0]], capture_output=True)
        assert r.returncode == 0
        payloads = []
        for inp, tag in ((png, "png"), (tga, "tga")):
            out = work / f"out_{tag}.astc"
            r = subprocess.run(
                [str(ASTCENC), "-cl", str(inp), str(out),
                 f"{BLOCK[rec['enum']]}x{BLOCK[rec['enum']]}",
                 "-medium", "-j", "1"] + opts_for(rec),
                capture_output=True, text=True)
            assert r.returncode == 0, r.stdout + r.stderr
            payloads.append(out.read_bytes()[16:])
        assert payloads[0] == payloads[1], s["label"]
        tested += 1
        print(f"TGA==PNG payload {s['label']} enum{rec['enum']}")
    print(f"selftest PASS ({tested} TGA/PNG identity encodes)")
    return dict(bc_decoder="byte-identical numpy", extraction_picks=len(picks),
                tga_png_identity=tested)


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--workers", type=int, default=3)
    ap.add_argument("--limit", type=int, default=0)
    ap.add_argument("--no-assemble", action="store_true")
    ap.add_argument("--assemble-only", action="store_true")
    ap.add_argument("--verify", action="store_true")
    ap.add_argument("--psnr-sample", action="store_true")
    ap.add_argument("--selftest", action="store_true")
    args = ap.parse_args(argv)
    assert ASTCENC.exists()
    bc = load_bc()
    OUT.mkdir(parents=True, exist_ok=True)
    BLOBS.mkdir(parents=True, exist_ok=True)
    META.mkdir(parents=True, exist_ok=True)
    summary = {}
    if SUMMARY.exists():
        try:
            summary = json.load(open(SUMMARY))
        except Exception:
            summary = {}
    if args.selftest:
        summary["selftest"] = selftest(bc)
    elif args.verify:
        summary["verify"] = verify(bc)
    elif args.psnr_sample:
        summary["psnr_sample"] = psnr_sample(bc)
        print(json.dumps(summary["psnr_sample"]["pooled"], indent=1))
    elif args.assemble_only:
        m = assemble(bc)
        summary["assemble"] = {k: m[k] for k in
                               ("complete", "count", "sidecar_bytes",
                                "blob_bytes", "by_enum")}
    else:
        run = run_transcode(bc, args.workers, args.limit)
        summary.setdefault("runs", []).append(run)
        if not args.no_assemble:
            m = assemble(bc)
            summary["assemble"] = {k: m[k] for k in
                                   ("complete", "count", "sidecar_bytes",
                                    "blob_bytes", "by_enum")}
        summary["workspace_bytes_end"] = workspace_bytes()
    tmp = SUMMARY.with_suffix(f".json.tmp{os.getpid()}")
    tmp.write_text(json.dumps(summary, indent=1, sort_keys=True,
                              default=str))
    os.replace(tmp, SUMMARY)
    print(f"summary {SUMMARY}")
    if summary.get("runs") and summary["runs"][-1].get("errors"):
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
