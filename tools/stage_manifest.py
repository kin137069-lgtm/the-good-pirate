#!/usr/bin/env python3
"""Staging manifest + dry-run planner (generic, public-safe).

Enumerates a local staging set (a game-data tree plus optional shader
dir / sidecar / keys files), records per-file size + SHA-256 in a JSON
manifest, and prints a dry-run staging plan with transfer-time
estimates at stated rates. It NEVER copies, moves, deletes or uploads
anything: there is deliberately no --apply mode. The manifest contains
file names and hashes of local data, so keep it wherever the data
itself is allowed to live (here: a gitignored build/ directory).

Reduced ("intro") set: derived from evidence, not hardcoded. Point
--census-log at a host-boot trace containing "[watch36] files sample"
blocks; the last block's opened paths (case-insensitively matched
against the game tree) plus --probe-file form the reduced game set.
Probed-but-absent paths are reported, not invented. Optional measured
subsets: a texture sidecar filtered to entries located in the reduced
set's .forge files (needs the sidecar manifest + enumeration JSON),
and a shader subset from a census directory of captured shaders.

Hashing: fresh SHA-256 for every file, in parallel (--workers), except
files named by --known-hash staged_rel=sha256, whose documented hash
is reused when the size also matches --known-size (hash_source is
recorded per file either way). --validate re-parses a manifest, checks
totals/existence/sizes, and spot-rehashes --spot staged paths.
"""
import argparse, concurrent.futures, hashlib, json, os, re, sys, time

CHUNK = 4 << 20


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        while True:
            b = f.read(CHUNK)
            if not b:
                break
            h.update(b)
    return h.hexdigest()


def tree(base):
    out = []
    for dp, dn, fn in os.walk(base):
        dn.sort()
        for name in sorted(fn):
            p = os.path.join(dp, name)
            out.append(os.path.relpath(p, base))
    return out


def census_paths(log_path):
    """Last [watch36] files block: [(rel_path, opens, fails), ...]."""
    text = open(log_path, errors="ignore").read()
    blocks = re.findall(
        r"\[watch36\] files sample paths=\d+ opens=\d+.*?\n"
        r"((?:\[watch36\]   .*\n)+)", text)
    if not blocks:
        raise SystemExit(f"no [watch36] files block in {log_path}")
    rows = []
    for line in blocks[-1].splitlines():
        m = re.match(r"\[watch36\]   (\S+) opens=(\d+) wopens=\d+ "
                     r"fails=(\d+)", line)
        if m:
            rows.append((m.group(1), int(m.group(2)), int(m.group(3))))
    return rows


def estimates(nbytes, rates):
    return {f"{r}MBps": round(nbytes / (r * 1e6), 1) for r in rates}


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--game-root", required=True,
                    help="cleaned game-data tree (staged as game/)")
    ap.add_argument("--msl-dir", help="shader dir (staged as msl/)")
    ap.add_argument("--sidecar", help="texture sidecar file (bundle root)")
    ap.add_argument("--keys", help="pipeline keys file (bundle root)")
    ap.add_argument("--exclude", action="append", default=[],
                    help="game-relative path to exclude (repeatable)")
    ap.add_argument("--manifest", help="write JSON manifest here (local)")
    ap.add_argument("--workers", type=int, default=3)
    ap.add_argument("--known-hash", action="append", default=[],
                    metavar="STAGED_REL=SHA256",
                    help="documented hash to reuse (repeatable)")
    ap.add_argument("--known-size", action="append", default=[],
                    metavar="STAGED_REL=BYTES",
                    help="size the documented hash was taken at")
    ap.add_argument("--census-log", help="boot trace for reduced set")
    ap.add_argument("--probe-file",
                    help="game-relative file the loader probes (reduced set)")
    ap.add_argument("--intro-extra", action="append", default=[],
                    help="extra game-relative file for the idle-safe "
                         "reduced variant (repeatable)")
    ap.add_argument("--sidecar-manifest",
                    help="sidecar JSON manifest (entries w/ blob_bytes)")
    ap.add_argument("--enumeration",
                    help="texture enumeration JSON (entries w/ forges)")
    ap.add_argument("--shader-census-dir",
                    help="dir of captured shaders named <fnv>_<stage>_*.dxbc")
    ap.add_argument("--rates", default="10,20,30,40",
                    help="transfer rates in MB/s for time ESTIMATES")
    ap.add_argument("--validate", metavar="MANIFEST",
                    help="validate an existing manifest instead of building")
    ap.add_argument("--spot", action="append", default=[],
                    help="staged_rel to spot-rehash under --validate")
    a = ap.parse_args()
    rates = [float(r) for r in a.rates.split(",") if r]

    # ---- collect staging set -------------------------------------------
    entries = []  # dicts: category, source (abs), staged_rel
    excluded = []
    game_files = tree(a.game_root)
    for rel in game_files:
        if rel in a.exclude:
            excluded.append({"path": rel,
                             "bytes": os.path.getsize(
                                 os.path.join(a.game_root, rel))})
        else:
            entries.append({"category": "game",
                            "source": os.path.join(a.game_root, rel),
                            "game_rel": rel,
                            "staged_rel": "game/" + rel})
    if a.msl_dir:
        for rel in tree(a.msl_dir):
            entries.append({"category": "msl",
                            "source": os.path.join(a.msl_dir, rel),
                            "staged_rel": "msl/" + rel})
    if a.sidecar:
        entries.append({"category": "sidecar", "source": a.sidecar,
                        "staged_rel": os.path.basename(a.sidecar)})
    if a.keys:
        entries.append({"category": "keys", "source": a.keys,
                        "staged_rel": os.path.basename(a.keys)})
    for e in entries:
        e["bytes"] = os.path.getsize(e["source"])

    if a.validate:
        return validate(a, entries)

    known = dict(kv.split("=", 1) for kv in a.known_hash)
    known_size = {k: int(v) for k, v in
                  (kv.split("=", 1) for kv in a.known_size)}
    fresh, reused = [], []
    for e in entries:
        if (e["staged_rel"] in known
                and known_size.get(e["staged_rel"]) == e["bytes"]):
            e["sha256"] = known[e["staged_rel"]]
            e["hash_source"] = "documented-reused"
            reused.append(e)
        else:
            fresh.append(e)
    t0 = time.time()
    with concurrent.futures.ThreadPoolExecutor(a.workers) as ex:
        for e, digest in zip(fresh, ex.map(
                lambda e: sha256_file(e["source"]), fresh)):
            e["sha256"] = digest
            e["hash_source"] = "computed-fresh"
    hash_s = time.time() - t0
    fresh_bytes = sum(e["bytes"] for e in fresh)

    totals = {}
    for e in entries:
        t = totals.setdefault(e["category"], {"files": 0, "bytes": 0})
        t["files"] += 1
        t["bytes"] += e["bytes"]
    payload = sum(e["bytes"] for e in entries)

    # ---- reduced (intro) set from census evidence ----------------------
    intro = None
    if a.census_log:
        by_lower = {e["game_rel"].lower(): e for e in entries
                    if e["category"] == "game"}
        rows = census_paths(a.census_log)
        picked, missing = [], []
        for rel, opens, fails in rows:
            hit = by_lower.get(rel.lower())
            if hit is not None and opens > 0:
                picked.append(hit)
            else:
                missing.append({"probed": rel, "opens": opens,
                                "fails": fails})
        if a.probe_file and by_lower[a.probe_file.lower()] not in picked:
            picked.append(by_lower[a.probe_file.lower()])
        picked.sort(key=lambda e: e["staged_rel"])
        extra = [by_lower[r.lower()] for r in a.intro_extra]
        non_game = [e for e in entries if e["category"] != "game"]
        intro = {
            "census_log": a.census_log,
            "game_files": [e["staged_rel"] for e in picked],
            "game_bytes": sum(e["bytes"] for e in picked),
            "probed_absent": missing,
            "idle_extra_files": [e["staged_rel"] for e in extra],
            "idle_extra_bytes": sum(e["bytes"] for e in extra),
        }
        base = intro["game_bytes"] + sum(e["bytes"] for e in non_game)
        intro["with_full_msl_keys_sidecar_bytes"] = base
        intro["idle_safe_with_full_msl_keys_sidecar_bytes"] = (
            base + intro["idle_extra_bytes"])
        intro["forges"] = sorted(
            os.path.basename(e["game_rel"]) for e in picked
            if e["game_rel"].lower().endswith(".forge"))

        # Measured sidecar subset: entries located in any reduced forge.
        if a.sidecar_manifest and a.enumeration:
            man = json.load(open(a.sidecar_manifest))
            enum = json.load(open(a.enumeration))
            enum_entries = enum["entries"] if isinstance(enum, dict) \
                else enum
            forges_of = {e["fnv"]: set(e.get("forges", []))
                         for e in enum_entries}
            forge_set = set(intro["forges"])
            sub = [e for e in man["entries"]
                   if forges_of.get(e["fnv"], set()) & forge_set]
            prim = [e for e in man["entries"]
                    if e["primary"]["forge"] in forge_set]
            def sidecar_file_bytes(arr):
                # v1 layout: 32 B header + 32 B/entry + blobs.
                return 32 + 32 * len(arr) + sum(
                    e["blob_bytes"] for e in arr)
            intro["sidecar_subset_measured"] = {
                "any_of_reduced_forges": {
                    "entries": len(sub),
                    "file_bytes_if_rebuilt": sidecar_file_bytes(sub)},
                "primary_in_reduced_forges": {
                    "entries": len(prim),
                    "file_bytes_if_rebuilt": sidecar_file_bytes(prim)},
                "full_entries": len(man["entries"]),
                "note": "measured only; subset file NOT built here",
            }
            msl_keys = sum(e["bytes"] for e in non_game
                           if e["category"] in ("msl", "keys"))
            intro["with_msl_keys_sidecar_subset_bytes"] = (
                intro["game_bytes"] + msl_keys
                + sidecar_file_bytes(sub))
            intro["idle_safe_with_msl_keys_sidecar_subset_bytes"] = (
                intro["with_msl_keys_sidecar_subset_bytes"]
                + intro["idle_extra_bytes"])
            intro["with_msl_keys_no_sidecar_bytes"] = (
                intro["game_bytes"] + msl_keys)

        # Measured shader subset from a capture census directory.
        if a.shader_census_dir and a.msl_dir:
            census = set()
            for f in os.listdir(a.shader_census_dir):
                parts = f.split("_")
                if len(parts) >= 2:
                    census.add(parts[0] + "_" + parts[1])
            msl = {e["staged_rel"][4:-4]: e for e in entries
                   if e["category"] == "msl"}
            hit = sorted(census & set(msl))
            intro["msl_subset_measured"] = {
                "census_shaders": len(census),
                "with_msl": len(hit),
                "without_msl_unsupported": sorted(census - set(msl)),
                "subset_bytes": sum(msl[k]["bytes"] for k in hit),
                "full_msl_bytes": totals["msl"]["bytes"],
                "msl_not_in_census": sorted(set(msl) - census),
            }

    manifest = {
        "schema": 1,
        "tool": "tools/stage_manifest.py",
        "dry_run_only": True,
        "layout": {
            "bundle": "<app>.app/{game/,msl/,<sidecar>,<keys>}",
            "documents": "Documents/{game/,msl/,<sidecar>,<keys>}",
            "writable": "Documents/save/ + Library/Application "
                        "Support/AC4/ (pipeline archive, logs)",
        },
        "totals_by_category": totals,
        "payload_bytes": payload,
        "payload_files": len(entries),
        "excluded": excluded,
        "hashing": {
            "computed_fresh_files": len(fresh),
            "computed_fresh_bytes": fresh_bytes,
            "documented_reused": [
                {"staged_rel": e["staged_rel"], "bytes": e["bytes"],
                 "sha256": e["sha256"]} for e in reused],
            "wall_s": round(hash_s, 1),
            "fresh_MB_per_s": round(fresh_bytes / hash_s / 1e6, 1)
            if hash_s else None,
            "workers": a.workers,
        },
        "transfer_estimates_seconds": {
            "note": "ESTIMATES at stated decimal MB/s rates, "
                    "payload bytes only, no protocol overhead",
            "full_payload": estimates(payload, rates),
        },
        "intro_reduced": intro,
        "files": [{k: e[k] for k in
                   ("category", "staged_rel", "bytes", "sha256",
                    "hash_source")} for e in entries],
    }
    if intro:
        for key in ("with_msl_keys_no_sidecar_bytes",
                    "with_msl_keys_sidecar_subset_bytes",
                    "idle_safe_with_msl_keys_sidecar_subset_bytes",
                    "with_full_msl_keys_sidecar_bytes"):
            if key in intro:
                manifest["transfer_estimates_seconds"][key] = \
                    estimates(intro[key], rates)

    # ---- dry-run report (copies nothing) -------------------------------
    print("DRY-RUN staging plan (nothing copied/moved/deleted)")
    for cat in sorted(totals):
        t = totals[cat]
        print(f"  {cat}: {t['files']} files {t['bytes']} B")
    print(f"  payload: {len(entries)} files {payload} B "
          f"({payload/1e9:.3f} GB / {payload/2**30:.3f} GiB)")
    print(f"  excluded: {excluded}")
    print(f"  hashing: fresh {len(fresh)} files {fresh_bytes} B in "
          f"{hash_s:.1f}s ({fresh_bytes/hash_s/1e6:.0f} MB/s, "
          f"{a.workers} workers); documented-reused "
          f"{[e['staged_rel'] for e in reused]}")
    if intro:
        print(f"  reduced game set: {len(intro['game_files'])} files "
              f"{intro['game_bytes']} B; forges {intro['forges']}")
        print(f"  probed-absent: {intro['probed_absent']}")
        for k, v in intro.items():
            if k.endswith("_bytes") and isinstance(v, int):
                print(f"  reduced {k}: {v} B ({v/1e9:.3f} GB)")
        if "sidecar_subset_measured" in intro:
            print(f"  sidecar subset measured: "
                  f"{intro['sidecar_subset_measured']}")
        if "msl_subset_measured" in intro:
            m = intro["msl_subset_measured"]
            print(f"  msl subset measured: census {m['census_shaders']} "
                  f"with_msl {m['with_msl']} subset {m['subset_bytes']} B "
                  f"full {m['full_msl_bytes']} B not_in_census "
                  f"{len(m['msl_not_in_census'])}")
    print(f"  transfer ESTIMATES (s) at {rates} MB/s: "
          f"{manifest['transfer_estimates_seconds']}")
    if a.manifest:
        os.makedirs(os.path.dirname(os.path.abspath(a.manifest)),
                    exist_ok=True)
        with open(a.manifest, "w") as f:
            json.dump(manifest, f, indent=1, sort_keys=False)
        print(f"  manifest: {a.manifest} "
              f"({os.path.getsize(a.manifest)} B)")
    return 0


def validate(a, entries):
    man = json.load(open(a.manifest or a.validate))
    by_staged = {e["staged_rel"]: e for e in entries}
    problems = []
    total = 0
    for f in man["files"]:
        total += f["bytes"]
        cur = by_staged.get(f["staged_rel"])
        if cur is None:
            problems.append(f"missing on disk: {f['staged_rel']}")
        elif cur["bytes"] != f["bytes"]:
            problems.append(f"size mismatch {f['staged_rel']}: "
                            f"manifest {f['bytes']} disk {cur['bytes']}")
    if total != man["payload_bytes"]:
        problems.append(f"payload total {total} != {man['payload_bytes']}")
    if len(man["files"]) != man["payload_files"]:
        problems.append("payload_files count mismatch")
    man_by = {f["staged_rel"]: f for f in man["files"]}
    for rel in a.spot:
        cur = by_staged.get(rel)
        if cur is None or rel not in man_by:
            problems.append(f"spot not found: {rel}")
            continue
        digest = sha256_file(cur["source"])
        ok = digest == man_by[rel]["sha256"]
        print(f"spot rehash {rel}: {cur['bytes']} B "
              f"{'OK' if ok else 'MISMATCH'} {digest}")
        if not ok:
            problems.append(f"spot hash mismatch: {rel}")
    print(f"validate {a.validate}: {len(man['files'])} files "
          f"{total} B problems={problems}")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
