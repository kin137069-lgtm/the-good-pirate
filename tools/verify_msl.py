#!/usr/bin/env python3
"""MSL verification prep for the AC4 iOS port (phase 28 track).

Two phases, one report:

  1. Structure phase (Linux + macOS): translate every translatable DXBC in
     build/shaders/ with src/metal/dxbc2msl.py, write the MSL to a bounded
     output dir (default build/msl-verify/msl/<fnv>_<stage>.metal, the
     runtime bundle name is the same stem with a .msl extension), and
     structure-check each file locally:
       - exactly one entry definition ac4_<stage>_<fnv> with the right
         qualifier (vertex/fragment/kernel void),
       - brace/paren/bracket balance (comments and strings stripped),
       - no UNSUPPORTED markers in a fully-translated shader, and the
         header unsupported/caveat counts cross-check the translator,
       - #include <metal_stdlib>, filename stage == parsed stage,
         no duplicate fnv+stage / entry points.
     GS/HS/DS have no Metal equivalent (dxbc2msl design): they are
     recorded as skipped, never generated, never silently counted pass.

  2. Compile phase (macOS / CI only): compile each generated file with
         xcrun -sdk iphoneos metal -c <file>.metal -o <file>.air
     falling back to the macosx SDK when iphoneos is unavailable.
     Per-shader pass/fail, warning count and first error lines land in
     the report. .air files are removed after sizing unless --keep-air
     (only files this script just created in <out>/air are touched).

Reports (in --out): report.json, report.csv, summary.txt.
The summary is also printed to stdout.

Exit codes:
  0  every translatable shader passed structure (and compile, if run)
  1  structure failure(s) / translation error(s) in translatable shaders
  2  compile failure(s) (structure was clean)
  3  environment / usage / storage problem (no shaders, output bound or
     workspace limit hit, compile requested but no Metal compiler)

Storage bound: generation aborts (exit 3) if cumulative MSL would exceed
--max-output-mb (default 512). When the output dir is under ~/workspace
and `du` is available, the workspace total is checked against
--workspace-limit-gb (default 100, Hamza's limit) before writing;
--no-workspace-check skips that (e.g. CI checkouts elsewhere).

Usage:
  tools/verify_msl.sh                      # auto: compile on Mac, else structure
  tools/verify_msl.py --mode structure     # Linux phase only
  tools/verify_msl.py --mode compile       # structure + metal -c (Mac/CI)
  tools/verify_msl.py --limit 5            # smoke subset (sorted order)
"""
import argparse
import collections
import concurrent.futures
import csv
import datetime
import importlib.util
import json
import os
import platform
import re
import shutil
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TRANSLATABLE = ("vs", "ps", "cs")
ENTRY_QUALIFIER = {"vs": "vertex", "ps": "fragment", "cs": "kernel void"}
FILENAME_RE = re.compile(r"^([0-9a-f]+)_([a-z]+)_(\d+)\.dxbc$")


def load_translator():
    path = os.path.join(REPO, "src", "metal", "dxbc2msl.py")
    spec = importlib.util.spec_from_file_location("ac4_dxbc2msl", path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def strip_comments_and_strings(text):
    """Blank out // /* */ comments and "..." strings, preserving newlines."""
    out = []
    i, n = 0, len(text)
    while i < n:
        if text.startswith("//", i):
            j = text.find("\n", i)
            j = n if j < 0 else j
            out.append(" " * (j - i))
            i = j
        elif text.startswith("/*", i):
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append("".join(c if c == "\n" else " " for c in text[i:j]))
            i = j
        elif text[i] == '"':
            j = i + 1
            while j < n and text[j] != '"':
                j += 2 if text[j] == "\\" else 1
            j = min(n, j + 1)
            out.append("".join(c if c == "\n" else " " for c in text[i:j]))
            i = j
        else:
            out.append(text[i])
            i += 1
    return "".join(out)


def balance_errors(text):
    stripped = strip_comments_and_strings(text)
    pairs = {"{": "}", "(": ")", "[": "]"}
    closers = {v: k for k, v in pairs.items()}
    stack = []
    errors = []
    for lineno, line in enumerate(stripped.splitlines(), 1):
        for ch in line:
            if ch in pairs:
                stack.append((ch, lineno))
            elif ch in closers:
                if not stack or stack[-1][0] != closers[ch]:
                    errors.append("unbalanced %r at line %d" % (ch, lineno))
                    return errors
                stack.pop()
    if stack:
        errors.append("unclosed %r opened at line %d (%d unclosed total)"
                      % (stack[-1][0], stack[-1][1], len(stack)))
    return errors


def structure_check(rec, msl, tr):
    """Return list of structure errors (empty == pass)."""
    errors = []
    fnv, stage = rec["fnv"], rec["stage"]
    entry = "ac4_%s_%s" % (stage, fnv)
    rec["entry"] = entry
    if not msl.strip():
        errors.append("empty MSL")
    if "#include <metal_stdlib>" not in msl:
        errors.append("missing #include <metal_stdlib>")
    if "using namespace metal;" not in msl:
        errors.append("missing 'using namespace metal;'")
    qualifier = ENTRY_QUALIFIER[stage]
    defs = re.findall(r"(?m)^%s\s+(?:\w+\s+)?%s\s*\("
                      % (re.escape(qualifier), re.escape(entry)), msl)
    if len(defs) != 1:
        errors.append("entry %s with qualifier %r found %d times (want 1)"
                      % (entry, qualifier, len(defs)))
    for line in msl.splitlines():
        if entry in line and line.lstrip().startswith(qualifier) and "//" in line:
            # A // comment in the one-line parameter list comments out the
            # remaining params and the opening brace: never compiles.
            errors.append("line comment in entry parameter list comments "
                          "out rest of entry line: ...%s"
                          % line[line.index("//"):line.index("//") + 40])
            break
    errors.extend(balance_errors(msl))
    unsupported_markers = msl.count("UNSUPPORTED")
    rec["unsupported_markers"] = unsupported_markers
    if rec["fully_translated"] and unsupported_markers:
        errors.append("fully-translated shader contains %d UNSUPPORTED "
                      "marker(s)" % unsupported_markers)
    if not rec["fully_translated"]:
        errors.append("not fully translated (unsupported=%d, decode_errors=%d)"
                      % (rec["unsupported"], rec["decode_errors"]))
    # Header cross-checks: counts dxbc2msl wrote vs translator counters.
    m = re.search(r"// unsupported: (\d+), caveats: (\d+), decode errors: (\d+)",
                  msl)
    if not m:
        errors.append("missing dxbc2msl header counts line")
    else:
        header = tuple(int(x) for x in m.groups())
        actual = (rec["unsupported"], rec["caveats"], rec["decode_errors"])
        if header != actual:
            errors.append("header counts %r != translator counts %r"
                          % (header, actual))
    header_caveats = sum(int(x) for x in
                         re.findall(r"(?m)^// caveat x(\d+):", msl))
    if header_caveats != rec["caveats"]:
        errors.append("header caveat lines sum %d != caveat count %d"
                      % (header_caveats, rec["caveats"]))
    rec["todo_markers"] = msl.count("TODO")
    return errors


def workspace_bytes(out_dir):
    """Bytes under ~/workspace if out_dir lives there, else None."""
    ws = os.path.join(os.path.expanduser("~"), "workspace")
    try:
        if os.path.commonpath([os.path.abspath(out_dir), ws]) != ws:
            return None
    except ValueError:
        return None
    if not shutil.which("du"):
        return None
    try:
        if platform.system() == "Darwin":
            out = subprocess.run(["du", "-sk", ws], capture_output=True,
                                 text=True, timeout=600)
            return int(out.stdout.split()[0]) * 1024
        out = subprocess.run(["du", "-sb", ws], capture_output=True,
                             text=True, timeout=600)
        return int(out.stdout.split()[0])
    except Exception:
        return None


def probe_metal_sdk(preferred, fallback):
    """Return (sdk, metal_version) or (None, reason)."""
    if platform.system() != "Darwin":
        return None, "not macOS (%s); Metal compiler unavailable" % platform.system()
    if not shutil.which("xcrun"):
        return None, "xcrun not found (Xcode command line tools missing)"
    reasons = []
    for sdk in (preferred, fallback):
        if not sdk:
            continue
        probe = subprocess.run(["xcrun", "-sdk", sdk, "-f", "metal"],
                               capture_output=True, text=True)
        if probe.returncode == 0 and probe.stdout.strip():
            ver = subprocess.run(["xcrun", "-sdk", sdk, "metal", "--version"],
                                 capture_output=True, text=True)
            version = (ver.stdout or ver.stderr).strip().splitlines()
            return sdk, (version[0] if version else "unknown")
        reasons.append("%s: %s" % (sdk, (probe.stderr or probe.stdout).strip()))
    return None, "no Metal compiler via xcrun (%s)" % "; ".join(reasons)


def compile_one(job):
    rec, msl_path, air_path, sdk, extra_flags, timeout, keep_air = job
    cmd = ["xcrun", "-sdk", sdk, "metal", "-c", msl_path, "-o", air_path]
    cmd[5:5] = extra_flags
    try:
        proc = subprocess.run(cmd, capture_output=True, text=True,
                              timeout=timeout)
        output = (proc.stdout or "") + (proc.stderr or "")
        rc = proc.returncode
    except subprocess.TimeoutExpired as exc:
        output = ((exc.stdout or b"").decode("utf-8", "replace")
                  if isinstance(exc.stdout, bytes) else (exc.stdout or ""))
        output += "\nverify_msl: compile timed out after %ds" % timeout
        rc = -1
    lines = [ln.rstrip() for ln in output.splitlines() if ln.strip()]
    error_lines = [ln for ln in lines if "error:" in ln][:5]
    if not error_lines and rc != 0:
        error_lines = lines[:5]
    air_bytes = os.path.getsize(air_path) if os.path.exists(air_path) else 0
    if not keep_air and os.path.exists(air_path):
        os.remove(air_path)  # only the .air this script just created
    return {
        "fnv": rec["fnv"], "stage": rec["stage"],
        "compile_status": "pass" if rc == 0 else "fail",
        "compile_rc": rc,
        "warning_count": sum(1 for ln in lines if "warning:" in ln),
        "first_error_lines": error_lines,
        "air_bytes": air_bytes,
    }


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--shaders", default=os.path.join(REPO, "build", "shaders"),
                    help="dir of <fnv>_<stage>_<size>.dxbc (default build/shaders)")
    ap.add_argument("--out", default=os.path.join(REPO, "build", "msl-verify"),
                    help="output dir for MSL + reports (default build/msl-verify)")
    ap.add_argument("--mode", choices=("auto", "structure", "compile"),
                    default="auto",
                    help="auto: compile if a Metal compiler is present, "
                         "else structure only")
    ap.add_argument("--sdk", default="iphoneos")
    ap.add_argument("--fallback-sdk", default="macosx")
    ap.add_argument("--jobs", type=int, default=min(4, os.cpu_count() or 1))
    ap.add_argument("--compile-timeout", type=int, default=120)
    ap.add_argument("--metal-flags", default="",
                    help="extra flags for metal -c, space-separated")
    ap.add_argument("--keep-air", action="store_true")
    ap.add_argument("--limit", type=int, default=0,
                    help="only the first N DXBC files (sorted); smoke runs")
    ap.add_argument("--max-output-mb", type=float, default=512)
    ap.add_argument("--workspace-limit-gb", type=float, default=100)
    ap.add_argument("--no-workspace-check", action="store_true")
    args = ap.parse_args(argv)

    shaders_dir = os.path.abspath(args.shaders)
    out_dir = os.path.abspath(args.out)
    if not os.path.isdir(shaders_dir):
        print("verify_msl: shaders dir not found: %s" % shaders_dir,
              file=sys.stderr)
        return 3
    files = sorted(f for f in os.listdir(shaders_dir) if f.endswith(".dxbc"))
    if not files:
        print("verify_msl: no .dxbc files in %s" % shaders_dir, file=sys.stderr)
        return 3
    truncated = bool(args.limit and args.limit < len(files))
    if truncated:
        files = files[:args.limit]

    ws_bytes = None
    if not args.no_workspace_check:
        ws_bytes = workspace_bytes(out_dir)
        if ws_bytes is not None:
            limit = int(args.workspace_limit_gb * 1e9)
            print("verify_msl: workspace %.1f GB / %.0f GB limit"
                  % (ws_bytes / 1e9, args.workspace_limit_gb))
            if ws_bytes >= limit:
                print("verify_msl: workspace at/over limit; refusing to write",
                      file=sys.stderr)
                return 3
            if ws_bytes + args.max_output_mb * 1e6 > limit:
                print("verify_msl: WARNING workspace + max output bound "
                      "would exceed the limit", file=sys.stderr)

    sdk, metal_info = (None, "structure mode")
    want_compile = args.mode in ("auto", "compile")
    if want_compile:
        sdk, metal_info = probe_metal_sdk(args.sdk, args.fallback_sdk)
        if sdk is None and args.mode == "compile":
            print("verify_msl: compile requested but %s" % metal_info,
                  file=sys.stderr)
            return 3
        if sdk is None:
            print("verify_msl: %s; running structure phase only" % metal_info)

    dxbc2msl = load_translator()
    msl_dir = os.path.join(out_dir, "msl")
    air_dir = os.path.join(out_dir, "air")
    os.makedirs(msl_dir, exist_ok=True)
    if sdk:
        os.makedirs(air_dir, exist_ok=True)

    records = []
    seen = {}
    total_msl_bytes = 0
    max_output = int(args.max_output_mb * 1e6)
    for name in files:
        rec = {"dxbc": name, "compile_status": "not_run",
               "structure_status": "not_run", "structure_errors": [],
               "first_error_lines": [], "warning_count": 0, "air_bytes": 0}
        m = FILENAME_RE.match(name)
        if not m:
            rec.update(fnv="", stage="", fully_translated=False,
                       unsupported=0, caveats=0, decode_errors=0,
                       structure_status="fail",
                       structure_errors=["filename does not match "
                                         "<fnv>_<stage>_<size>.dxbc"])
            records.append(rec)
            continue
        fnv, file_stage = m.group(1), m.group(2)
        rec.update(fnv=fnv, stage=file_stage)
        key = (fnv, file_stage)
        if key in seen:
            rec.update(fully_translated=False, unsupported=0, caveats=0,
                       decode_errors=0, structure_status="fail",
                       structure_errors=["duplicate fnv+stage, also %s"
                                         % seen[key]])
            records.append(rec)
            continue
        seen[key] = name
        path = os.path.join(shaders_dir, name)
        rec["dxbc_bytes"] = os.path.getsize(path)
        try:
            sh, tr, msl = dxbc2msl.translate_file(path)
        except Exception as exc:  # parse/translate failure: counted, not hidden
            rec.update(fully_translated=False, unsupported=0, caveats=0,
                       decode_errors=0, structure_status="fail",
                       structure_errors=["translate error: %r" % (exc,)])
            records.append(rec)
            continue
        rec.update(
            parsed_stage=sh.stage,
            insns=len(sh.insns),
            unsupported=tr.unsupported_total,
            unsupported_kinds=dict(sorted(tr.unsupported.items())),
            caveats=sum(tr.caveats.values()),
            caveat_kinds=dict(sorted(tr.caveats.items())),
            decode_errors=len(sh.decode_errors),
            fully_translated=bool(tr.fully_translated),
        )
        if sh.stage != file_stage:
            rec["structure_status"] = "fail"
            rec["structure_errors"] = ["filename stage %r != parsed stage %r"
                                       % (file_stage, sh.stage)]
            records.append(rec)
            continue
        if file_stage not in TRANSLATABLE:
            rec["structure_status"] = "skipped_unsupported_stage"
            rec["compile_status"] = "skipped_unsupported_stage"
            records.append(rec)
            continue
        msl_name = "%s_%s.metal" % (fnv, file_stage)
        msl_bytes = len(msl.encode("utf-8"))
        total_msl_bytes += msl_bytes
        if total_msl_bytes > max_output:
            print("verify_msl: MSL output would exceed bound %g MB at %s; "
                  "aborting (raise --max-output-mb if intended)"
                  % (args.max_output_mb, name), file=sys.stderr)
            return 3
        with open(os.path.join(msl_dir, msl_name), "w") as f:
            f.write(msl)
        rec.update(msl_file="msl/" + msl_name, msl_bytes=msl_bytes)
        errors = structure_check(rec, msl, tr)
        rec["structure_errors"] = errors
        rec["structure_status"] = "pass" if not errors else "fail"
        records.append(rec)

    if sdk:
        jobs = []
        extra = args.metal_flags.split() if args.metal_flags else []
        for rec in records:
            if rec["structure_status"] != "pass":
                if rec["compile_status"] == "not_run":
                    rec["compile_status"] = "skipped_structure_fail"
                continue
            msl_path = os.path.join(out_dir, rec["msl_file"])
            air_path = os.path.join(
                air_dir, "%s_%s.air" % (rec["fnv"], rec["stage"]))
            jobs.append((rec, msl_path, air_path, sdk, extra,
                         args.compile_timeout, args.keep_air))
        by_key = {(r["fnv"], r["stage"]): r for r in records}
        with concurrent.futures.ThreadPoolExecutor(
                max_workers=max(1, args.jobs)) as pool:
            for result in pool.map(compile_one, jobs):
                rec = by_key[(result["fnv"], result["stage"])]
                rec.update({k: v for k, v in result.items()
                            if k not in ("fnv", "stage")})
                rec["sdk"] = sdk

    per_stage = collections.defaultdict(collections.Counter)
    for rec in records:
        per_stage[rec["stage"] or "?"]["total"] += 1
        per_stage[rec["stage"] or "?"]["structure_" + rec["structure_status"]] += 1
        per_stage[rec["stage"] or "?"]["compile_" + rec["compile_status"]] += 1
    summary = {
        "dxbc_total": len(records),
        "truncated_by_limit": truncated,
        "translatable": sum(1 for r in records if r["stage"] in TRANSLATABLE),
        "skipped_unsupported_stage": sum(
            1 for r in records
            if r["structure_status"] == "skipped_unsupported_stage"),
        "fully_translated": sum(1 for r in records if r.get("fully_translated")),
        "structure_pass": sum(1 for r in records
                              if r["structure_status"] == "pass"),
        "structure_fail": sum(1 for r in records
                              if r["structure_status"] == "fail"),
        "compile_pass": sum(1 for r in records
                            if r["compile_status"] == "pass"),
        "compile_fail": sum(1 for r in records
                            if r["compile_status"] == "fail"),
        "compile_not_run": sum(1 for r in records
                               if r["compile_status"] == "not_run"),
        "caveats_total": sum(r.get("caveats", 0) for r in records),
        "shaders_with_caveats": sum(1 for r in records if r.get("caveats")),
        "zero_caveat_fully_translated": sum(
            1 for r in records
            if r.get("fully_translated") and not r.get("caveats")),
        "unsupported_insns_total": sum(r.get("unsupported", 0) for r in records),
        "msl_bytes_total": total_msl_bytes,
        "per_stage": {k: dict(sorted(v.items()))
                      for k, v in sorted(per_stage.items())},
    }
    meta = {
        "generated_at_utc": datetime.datetime.now(
            datetime.timezone.utc).isoformat(timespec="seconds"),
        "platform": platform.platform(),
        "mode_requested": args.mode,
        "compile_sdk": sdk,
        "metal": metal_info if sdk else None,
        "shaders_dir": shaders_dir,
        "out_dir": out_dir,
        "workspace_bytes_before": ws_bytes,
        "max_output_mb": args.max_output_mb,
    }
    with open(os.path.join(out_dir, "report.json"), "w") as f:
        json.dump({"meta": meta, "summary": summary, "shaders": records},
                  f, indent=1, sort_keys=True)
        f.write("\n")
    csv_fields = ["fnv", "stage", "dxbc", "dxbc_bytes", "msl_file",
                  "msl_bytes", "insns", "fully_translated", "unsupported",
                  "caveats", "decode_errors", "structure_status",
                  "structure_errors", "compile_status", "sdk",
                  "warning_count", "air_bytes", "first_error"]
    with open(os.path.join(out_dir, "report.csv"), "w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=csv_fields, extrasaction="ignore")
        writer.writeheader()
        for rec in records:
            row = dict(rec)
            row["structure_errors"] = "; ".join(rec["structure_errors"])
            row["first_error"] = (rec["first_error_lines"][0]
                                  if rec["first_error_lines"] else "")
            writer.writerow(row)

    lines = [
        "AC4 MSL verification (%s)" % meta["generated_at_utc"],
        "platform: %s" % meta["platform"],
        "compile sdk: %s%s" % (sdk or "none (structure phase only)",
                               (" (%s)" % metal_info) if sdk else ""),
        "dxbc total: %d%s" % (summary["dxbc_total"],
                              " (truncated by --limit)" if truncated else ""),
        "translatable (vs/ps/cs): %d" % summary["translatable"],
        "skipped GS/HS/DS (no Metal equivalent): %d"
        % summary["skipped_unsupported_stage"],
        "fully translated: %d" % summary["fully_translated"],
        "structure: %d pass, %d fail"
        % (summary["structure_pass"], summary["structure_fail"]),
        "compile: %d pass, %d fail, %d not run"
        % (summary["compile_pass"], summary["compile_fail"],
           summary["compile_not_run"]),
        "caveats: %d total across %d shaders; %d fully-translated "
        "zero-caveat" % (summary["caveats_total"],
                         summary["shaders_with_caveats"],
                         summary["zero_caveat_fully_translated"]),
        "unsupported insns (all stages): %d"
        % summary["unsupported_insns_total"],
        "MSL generated: %d bytes in %s" % (total_msl_bytes, msl_dir),
        "per stage:",
    ]
    for stage, counts in summary["per_stage"].items():
        lines.append("  %s: %s" % (stage, ", ".join(
            "%s=%d" % kv for kv in counts.items())))
    fails = [r for r in records if r["structure_status"] == "fail"
             or r["compile_status"] == "fail"]
    if fails:
        lines.append("failures (first 20):")
        for rec in fails[:20]:
            detail = ("; ".join(rec["structure_errors"])
                      or (rec["first_error_lines"][0]
                          if rec["first_error_lines"] else ""))
            lines.append("  %s_%s %s" % (rec["fnv"], rec["stage"], detail))
    text = "\n".join(lines) + "\n"
    with open(os.path.join(out_dir, "summary.txt"), "w") as f:
        f.write(text)
    sys.stdout.write(text)
    print("reports: %s" % ", ".join(
        os.path.join(out_dir, n)
        for n in ("report.json", "report.csv", "summary.txt")))

    if summary["structure_fail"]:
        return 1
    if summary["compile_fail"]:
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
