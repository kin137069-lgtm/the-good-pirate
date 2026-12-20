#!/bin/bash
# package_ipa.sh — placeholder ad-hoc signing packaging (phase 44).
#
# Takes an UNSIGNED, data-less .app or .ipa (the TheGoodPirateFull /
# TheGoodPirateFullArchive build, CODE_SIGNING_ALLOWED=NO) and produces
# an .ipa whose app carries a placeholder ad-hoc signature claiming the
# entitlements in src/ios/TheGoodPirate.entitlements
# (com.apple.developer.kernel.increased-memory-limit). Sideloaders read
# requested entitlements from the signature they replace, so an unsigned
# binary asks for nothing and the entitlement is silently dropped
# (phase43_signing.md, Gate A). This script is Gate A only: the App ID
# capability (Gate B — AltStore support / GetMoreRam / paid portal) is
# still required, and the sideloader re-signs with Hamza's identity.
# Ad-hoc signing needs no certificate, team, or provisioning profile,
# and the output is NOT installable as-is on a stock phone.
#
# Generic: no game data, no derived data, nothing project-specific
# beyond the default entitlements path and the data-less assertions.
# Local only — never run this in public CI (the full binary is derived
# and must never be published; see project.yml).
#
# Usage:
#   tools/package_ipa.sh [--dry-run] [--entitlements PATH]
#                        [--output OUT.ipa] INPUT.app|INPUT.ipa
#   tools/package_ipa.sh --help
#
#   --dry-run        Do everything except codesign: stage, assert
#                    data-less, re-zip, sha256. Works on Linux. The
#                    output is UNSIGNED (default name gets -dryrun);
#                    never hand it to a sideloader as the real thing.
#   --entitlements   Default: src/ios/TheGoodPirate.entitlements.
#                    Must claim increased-memory-limit (checked).
#   --output         Default: <input-name>-adhoc.ipa next to the input
#                    (-adhoc-dryrun.ipa in dry-run). Refuses to
#                    overwrite the input; overwrites an existing
#                    output file.
#
# Exit codes: 0 ok · 2 usage/input · 3 environment (not macOS or no
# codesign, and not --dry-run) · 4 data-less assertion failed ·
# 5 signing/verification failed.
#
# Real run requires macOS + Xcode command-line tools (codesign, ditto).
# python3 is used for plist/zip/Mach-O inspection on both platforms.

set -u

DRY_RUN=0
ENTITLEMENTS=""
OUTPUT=""
INPUT=""

usage() { sed -n '2,43p' "$0" | sed 's/^# \{0,1\}//'; }

die() { # die <exit-code> <message...>
    code=$1; shift
    echo "package_ipa: ERROR: $*" >&2
    exit "$code"
}

while [ $# -gt 0 ]; do
    case "$1" in
        --dry-run) DRY_RUN=1; shift ;;
        --entitlements)
            [ $# -ge 2 ] || die 2 "--entitlements needs a path"
            ENTITLEMENTS=$2; shift 2 ;;
        --output|-o)
            [ $# -ge 2 ] || die 2 "--output needs a path"
            OUTPUT=$2; shift 2 ;;
        --help|-h) usage; exit 0 ;;
        --) shift; break ;;
        -*) die 2 "unknown option: $1 (try --help)" ;;
        *)
            [ -z "$INPUT" ] || die 2 "exactly one input expected"
            INPUT=$1; shift ;;
    esac
done
[ $# -eq 0 ] || { [ -z "$INPUT" ] && [ $# -eq 1 ] && INPUT=$1 || die 2 "exactly one input expected"; }
[ -n "$INPUT" ] || { usage >&2; die 2 "no input given"; }
[ -e "$INPUT" ] || die 2 "input not found: $INPUT"
command -v python3 >/dev/null 2>&1 || die 3 "python3 not found (needed for plist/zip inspection)"

SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd) || die 3 "cannot resolve script dir"
REPO_ROOT=$(dirname "$SCRIPT_DIR")
[ -n "$ENTITLEMENTS" ] || ENTITLEMENTS="$REPO_ROOT/src/ios/TheGoodPirate.entitlements"
[ -f "$ENTITLEMENTS" ] || die 2 "entitlements file not found: $ENTITLEMENTS"
grep -q 'com\.apple\.developer\.kernel\.increased-memory-limit' "$ENTITLEMENTS" \
    || die 2 "entitlements file does not claim increased-memory-limit: $ENTITLEMENTS (placeholder signature would ask for nothing — phase 43 Gate A)"

# Environment gate, before doing any work: a real run is macOS-only.
OS=$(uname -s)
if [ "$DRY_RUN" -eq 0 ]; then
    if [ "$OS" != "Darwin" ] || ! command -v codesign >/dev/null 2>&1; then
        die 3 "ad-hoc signing needs macOS + codesign (this is $OS$(command -v codesign >/dev/null 2>&1 || echo ', no codesign')). Re-run on a Mac, or use --dry-run here to validate staging/data-less/zip/sha256 without signing."
    fi
fi

# Default output name, next to the input.
if [ -z "$OUTPUT" ]; then
    in_dir=$(dirname "$INPUT"); in_base=$(basename "$INPUT")
    in_stem=${in_base%.*}
    if [ "$DRY_RUN" -eq 1 ]; then OUTPUT="$in_dir/$in_stem-adhoc-dryrun.ipa"
    else OUTPUT="$in_dir/$in_stem-adhoc.ipa"; fi
fi
case "$OUTPUT" in *.ipa) ;; *) die 2 "output must end in .ipa: $OUTPUT" ;; esac
# Refuse output == input (compare canonical-ish absolute paths).
abs_path() { case "$1" in /*) echo "$1" ;; *) echo "$(pwd)/$1" ;; esac; }
[ "$(abs_path "$OUTPUT")" != "$(abs_path "$INPUT")" ] \
    || die 2 "output would overwrite the input: $OUTPUT"

WORK=$(mktemp -d "${TMPDIR:-/tmp}/package_ipa.XXXXXX") || die 3 "mktemp failed"
trap 'rm -rf "$WORK"' EXIT INT TERM
mkdir -p "$WORK/Payload" || die 3 "cannot create staging dir"

# ---- Stage the .app -------------------------------------------------
case "$INPUT" in
    *.app)
        [ -d "$INPUT" ] || die 2 "input .app is not a directory: $INPUT"
        APP_NAME=$(basename "$INPUT")
        if [ "$OS" = "Darwin" ] && command -v ditto >/dev/null 2>&1; then
            ditto "$INPUT" "$WORK/Payload/$APP_NAME" || die 2 "failed to copy $INPUT"
        else
            cp -a "$INPUT" "$WORK/Payload/$APP_NAME" || die 2 "failed to copy $INPUT"
        fi
        ;;
    *.ipa)
        # python zipfile with a zip-slip guard; preserves unix modes.
        python3 - "$INPUT" "$WORK" <<'PYEOF' || die 2 "failed to unzip IPA: $INPUT"
import os, sys, zipfile
src, dest = sys.argv[1], sys.argv[2]
with zipfile.ZipFile(src) as z:
    for info in z.infolist():
        name = info.filename
        if name.startswith("/") or ".." in name.split("/"):
            sys.exit("unsafe path in IPA: %r" % name)
        target = os.path.join(dest, name)
        if name.endswith("/"):
            os.makedirs(target, exist_ok=True)
            continue
        os.makedirs(os.path.dirname(target), exist_ok=True)
        with z.open(info) as r, open(target, "wb") as w:
            w.write(r.read())
        mode = (info.external_attr >> 16) & 0o7777
        if mode:
            os.chmod(target, mode)
PYEOF
        ;;
    *) die 2 "input must be a .app directory or .ipa file: $INPUT" ;;
esac

# Exactly one Payload/*.app.
APP=""
count=0
for d in "$WORK"/Payload/*.app; do
    [ -d "$d" ] || continue
    APP=$d; count=$((count + 1))
done
[ "$count" -eq 1 ] || die 2 "expected exactly one Payload/*.app, found $count"
APP_NAME=$(basename "$APP")
echo "package_ipa: staged $APP_NAME from $INPUT"

# ---- Inspect bundle: Info.plist, executable, arm64 ------------------
# Prints: bundle_id<TAB>executable_name ; exits nonzero with a message.
BUNDLE_INFO=$(python3 - "$APP" <<'PYEOF'
import os, plistlib, struct, sys
app = sys.argv[1]
plist_path = os.path.join(app, "Info.plist")
if not os.path.isfile(plist_path):
    sys.exit("no Info.plist in %s" % app)
with open(plist_path, "rb") as f:
    plist = plistlib.load(f)
# A manually packaged IPA must carry the EXPANDED plist Xcode would
# emit. Shipping src/ios/Info.plist raw leaves $(PRODUCT_BUNDLE_IDENTIFIER)
# unexpanded and CFBundleExecutable missing, and LiveContainer then
# fails mapping ".../$(PRODUCT_BUNDLE_IDENTIFIER).app/(null)"
# (phase 53 device photo, 2026-12-20). Reject any build-setting
# placeholder anywhere in the plist, not just the known keys.
def _strings(v):
    if isinstance(v, str):
        yield v
    elif isinstance(v, dict):
        for x in v.values():
            yield from _strings(x)
    elif isinstance(v, (list, tuple)):
        for x in v:
            yield from _strings(x)
_placeholders = sorted({s for s in _strings(plist) if "$(" in s})
if _placeholders:
    sys.exit("Info.plist has unexpanded build-setting placeholders %r; "
             "expand CFBundleIdentifier/CFBundleExecutable/version to "
             "literals before packaging" % _placeholders)
for _key in ("CFBundleIdentifier", "CFBundleShortVersionString",
             "CFBundleVersion"):
    if not plist.get(_key):
        sys.exit("Info.plist has no %s" % _key)
exe_name = plist.get("CFBundleExecutable")
if not exe_name:
    sys.exit("Info.plist has no CFBundleExecutable")
exe = os.path.join(app, exe_name)
if not os.path.isfile(exe):
    sys.exit("executable missing: %s" % exe)
if not os.access(exe, os.X_OK):
    sys.exit("executable is not +x: %s" % exe)
# Mach-O check: thin 64-bit (MH_MAGIC_64) or fat with an arm64 slice.
# CPU_TYPE_ARM64 = 0x0100000C. Definitive non-arm64 is a hard error;
# an unparseable header only warns (codesign will judge on macOS).
with open(exe, "rb") as f:
    head = f.read(4096)
ARM64 = 0x0100000C
def cpu_at(off, endian):
    return struct.unpack_from(endian + "I", head, off)[0]
archs = []
if len(head) >= 8:
    magic_le = struct.unpack_from("<I", head, 0)[0]
    magic_be = struct.unpack_from(">I", head, 0)[0]
    if magic_le == 0xFEEDFACF:      # MH_MAGIC_64, little-endian file
        archs = [cpu_at(4, "<")]
    elif magic_be == 0xFEEDFACF:    # MH_CIGAM_64
        archs = [cpu_at(4, ">")]
    elif magic_be == 0xCAFEBABE and len(head) >= 8:  # FAT_MAGIC (BE)
        n = struct.unpack_from(">I", head, 4)[0]
        for i in range(min(n, 16)):
            off = 8 + i * 20
            if off + 4 <= len(head):
                archs.append(cpu_at(off, ">"))
if archs and ARM64 not in archs:
    sys.exit("executable has no arm64 slice (cputypes=%s): %s"
             % (",".join(hex(a) for a in archs), exe))
if not archs:
    print("package_ipa: WARNING: could not parse Mach-O header of %s"
          % exe, file=sys.stderr)
print("%s\t%s" % (plist.get("CFBundleIdentifier", "?"), exe_name))
PYEOF
) || die 2 "bundle inspection failed for $APP_NAME"
BUNDLE_ID=$(printf '%s' "$BUNDLE_INFO" | cut -f1)
EXE_NAME=$(printf '%s' "$BUNDLE_INFO" | cut -f2)
echo "package_ipa: bundle id $BUNDLE_ID, executable $EXE_NAME (arm64)"
case "$BUNDLE_ID" in
    *.full) ;;
    *) echo "package_ipa: WARNING: bundle id does not end in .full — this looks like the public shell target, not TheGoodPirateFull/FullArchive. Signing anyway; check you packaged the right build." >&2 ;;
esac

# ---- Assert data-less -----------------------------------------------
# The IPA must carry code only: game data, MSL/shaders and the ASTC
# sidecar are staged into Documents on device (phase 41-43). Anything
# below inside the .app means the wrong build was packaged — and, for
# derived payloads, a public-exposure risk if it ever left the machine.
OFFENDERS=$(python3 - "$APP" <<'PYEOF'
import os, sys
app = sys.argv[1]
bad_dirs = {"game", "msl", "shaders"}
bad_files = {"astc_phase38_sidecar.bin", "pipeline_keys.bin"}
hits = []
for root, dirs, files in os.walk(app):
    for d in list(dirs):
        if d.lower() in bad_dirs:
            hits.append(os.path.relpath(os.path.join(root, d), app) + "/")
            dirs.remove(d)  # report the dir once, not every file in it
    for fn in files:
        low = fn.lower()
        if (low in bad_files or low.endswith(".msl")
                or "sidecar" in low or low.endswith((".forge", ".pck"))):
            hits.append(os.path.relpath(os.path.join(root, fn), app))
for h in sorted(hits):
    print(h)
PYEOF
)
if [ -n "$OFFENDERS" ]; then
    echo "package_ipa: ERROR: bundle is not data-less; refusing to package:" >&2
    printf '%s\n' "$OFFENDERS" | sed 's/^/  /' >&2
    echo "package_ipa: stage game/msl/sidecar into Documents on device instead (phase 43)." >&2
    exit 4
fi
echo "package_ipa: data-less assertion passed (no game/ msl/ shaders/ sidecar pipeline_keys)"

APP_BYTES=$(python3 - "$APP" <<'PYEOF'
import os, sys
total = 0
for root, dirs, files in os.walk(sys.argv[1]):
    for fn in files:
        try:
            total += os.path.getsize(os.path.join(root, fn))
        except OSError:
            pass
print(total)
PYEOF
)
APP_MB=$((APP_BYTES / 1048576))
echo "package_ipa: app size ${APP_MB} MB"
if [ "$APP_MB" -gt 600 ]; then
    echo "package_ipa: WARNING: app is ${APP_MB} MB; the data-less full binary is ~236 MB — check nothing extra was staged into the bundle." >&2
fi

# A stale provisioning profile would misrepresent the placeholder
# signature; the sideloader installs its own. Drop it if present.
if [ -f "$APP/embedded.mobileprovision" ]; then
    rm -f "$APP/embedded.mobileprovision"
    echo "package_ipa: removed stale embedded.mobileprovision"
fi

# ---- Sign (macOS) or dry-run ----------------------------------------
if [ "$DRY_RUN" -eq 1 ]; then
    echo "package_ipa: DRY RUN — skipping codesign. Output IPA will be UNSIGNED"
    echo "package_ipa: and must not be handed to a sideloader as the real build."
    echo "package_ipa: would run: codesign --force --sign - --entitlements $ENTITLEMENTS $APP_NAME"
else
    # Nested code first (frameworks/dylibs/appextensions), deepest path
    # first, then the app itself with the entitlements claim.
    find "$APP" \( -name '*.framework' -o -name '*.dylib' -o -name '*.appex' \) -print \
        | awk '{ print length, $0 }' | sort -rn | cut -d' ' -f2- \
        | while IFS= read -r nested; do
            echo "package_ipa: ad-hoc signing nested: ${nested#"$APP"/}"
            codesign --force --sign - --timestamp=none "$nested" \
                || die 5 "codesign failed on nested code: $nested"
          done
    # The while loop runs in a subshell (pipeline); a die there exits
    # the subshell only, so check the pipeline status explicitly.
    [ $? -eq 0 ] || die 5 "nested codesign failed"

    echo "package_ipa: ad-hoc signing $APP_NAME with entitlements claim"
    codesign --force --sign - --timestamp=none \
        --entitlements "$ENTITLEMENTS" "$APP" \
        || die 5 "codesign failed on $APP_NAME"

    codesign --verify --strict --verbose=2 "$APP" \
        || die 5 "codesign --verify failed on $APP_NAME"
    echo "package_ipa: codesign --verify passed"

    # The placeholder claim must be readable back out of the signature;
    # that readable claim is the whole point (Gate A).
    ENT_OUT=$(codesign -d --entitlements :- "$APP" 2>/dev/null) \
        || die 5 "could not read entitlements back from signature"
    printf '%s' "$ENT_OUT" | grep -q 'com\.apple\.developer\.kernel\.increased-memory-limit' \
        || die 5 "signed entitlements do not claim increased-memory-limit; sideloader would drop it"
    echo "package_ipa: verified entitlements in signature:"
    printf '%s\n' "$ENT_OUT" | sed 's/^/  /'
    codesign -dvv "$APP" 2>&1 | grep -E '^(Identifier|Signature|Authority)=' \
        | sed 's/^/package_ipa: /' || true
fi

# ---- Re-zip as IPA ----------------------------------------------------
rm -f "$OUTPUT"
if [ "$OS" = "Darwin" ] && command -v ditto >/dev/null 2>&1; then
    ( cd "$WORK" && ditto -c -k --sequesterRsrc --keepParent Payload "$WORK/out.ipa" ) \
        || die 5 "ditto zip failed"
    mv "$WORK/out.ipa" "$OUTPUT" || die 5 "cannot write output: $OUTPUT"
else
    python3 - "$WORK" "$OUTPUT" <<'PYEOF' || die 5 "zip failed"
import os, sys, zipfile
work, out = sys.argv[1], sys.argv[2]
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
    for root, dirs, files in os.walk(os.path.join(work, "Payload")):
        for fn in files:
            full = os.path.join(root, fn)
            arc = os.path.relpath(full, work)
            info = zipfile.ZipInfo(arc)
            info.external_attr = (os.stat(full).st_mode & 0xFFFF) << 16
            info.compress_type = zipfile.ZIP_DEFLATED
            with open(full, "rb") as f:
                z.writestr(info, f.read())
PYEOF
fi
[ -f "$OUTPUT" ] || die 5 "output was not created: $OUTPUT"

# ---- sha256 -----------------------------------------------------------
if command -v shasum >/dev/null 2>&1; then
    SHA=$(shasum -a 256 "$OUTPUT" | awk '{print $1}')
elif command -v sha256sum >/dev/null 2>&1; then
    SHA=$(sha256sum "$OUTPUT" | awk '{print $1}')
else
    SHA=$(python3 -c 'import hashlib,sys;print(hashlib.sha256(open(sys.argv[1],"rb").read()).hexdigest())' "$OUTPUT")
fi
printf '%s  %s\n' "$SHA" "$(basename "$OUTPUT")" > "$OUTPUT.sha256" \
    || die 5 "cannot write $OUTPUT.sha256"

OUT_MB=$(( $(python3 -c 'import os,sys;print(os.path.getsize(sys.argv[1]))' "$OUTPUT") / 1048576 ))
echo "package_ipa: done"
echo "  output:      $OUTPUT (${OUT_MB} MB)"
echo "  sha256:      $SHA"
echo "  sidecar:     $OUTPUT.sha256"
if [ "$DRY_RUN" -eq 1 ]; then
    echo "  signature:   NONE (dry run — unsigned, do not install/sideload)"
else
    echo "  signature:   ad-hoc placeholder claiming increased-memory-limit"
    echo "  next:        sideload with AltStore/SideStore (Gate B: App ID"
    echo "               capability — phase43_signing.md), stage data into"
    echo "               Documents, check AC4PERF launch limit in ac4.log"
fi
exit 0
