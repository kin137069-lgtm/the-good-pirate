#!/bin/bash
# test_package_ipa.sh — dry-run tests for tools/package_ipa.sh (phase 44).
# Builds a FAKE data-less .app fixture (synthetic bytes only — no game
# data, no derived data) in a temp dir and checks: dry-run packaging,
# sha256 sidecar, IPA layout, data-less rejections, entitlements gate,
# and the clear environment failure for a real (non-dry-run) run
# without macOS/codesign. The real codesign path can only run on macOS;
# on a Mac this script additionally does one real ad-hoc sign + verify
# round-trip on the fixture.
# Usage: tools/test_package_ipa.sh   (exit 0 = all pass)

set -u
cd "$(dirname "$0")/.." || exit 3
PKG=tools/package_ipa.sh
WORK=$(mktemp -d "${TMPDIR:-/tmp}/test_package_ipa.XXXXXX") || exit 3
trap 'rm -rf "$WORK"' EXIT INT TERM
PASS=0; FAIL=0

ok()   { PASS=$((PASS + 1)); echo "ok   - $1"; }
bad()  { FAIL=$((FAIL + 1)); echo "FAIL - $1"; }
# expect_exit <wanted> <name> <cmd...>
expect_exit() {
    want=$1; name=$2; shift 2
    "$@" >"$WORK/last.log" 2>&1; got=$?
    if [ "$got" -eq "$want" ]; then ok "$name (exit $got)"
    else bad "$name (want exit $want, got $got)"; sed 's/^/       /' "$WORK/last.log"; fi
}

# ---- Fixture: fake TheGoodPirateFull.app, arm64 Mach-O header only ---
make_app() { # make_app <dir>
    mkdir -p "$1"
    python3 - "$1" <<'PYEOF'
import os, plistlib, struct, sys
app = sys.argv[1]
with open(os.path.join(app, "Info.plist"), "wb") as f:
    plistlib.dump({
        "CFBundleExecutable": "TheGoodPirateFull",
        "CFBundleIdentifier": "local.hamza.thegoodpirate.full",
        "CFBundleName": "The Good Pirate",
        "CFBundlePackageType": "APPL",
        "CFBundleShortVersionString": "0.78",
        "CFBundleVersion": "78",
    }, f)
# Minimal thin Mach-O 64 header: MH_MAGIC_64 + CPU_TYPE_ARM64.
exe = os.path.join(app, "TheGoodPirateFull")
with open(exe, "wb") as f:
    f.write(struct.pack("<IIIIIIII", 0xFEEDFACF, 0x0100000C, 0, 2,
                        0, 0, 0, 0))
    f.write(b"\0" * 4096)
os.chmod(exe, 0o755)
with open(os.path.join(app, "Assets.car"), "wb") as f:
    f.write(b"fake-assets")
PYEOF
}
make_app "$WORK/TheGoodPirateFull.app"

# 1. Dry-run from .app: packages, names output -dryrun, sha sidecar ok.
expect_exit 0 "dry-run .app packages" \
    "$PKG" --dry-run "$WORK/TheGoodPirateFull.app"
OUT="$WORK/TheGoodPirateFull-adhoc-dryrun.ipa"
[ -f "$OUT" ] && ok "dry-run output exists" || bad "dry-run output missing: $OUT"
grep -q "UNSIGNED" "$WORK/last.log" \
    && ok "dry-run warns unsigned" || bad "dry-run unsigned warning missing"
if [ -f "$OUT.sha256" ]; then
    want=$(awk '{print $1}' "$OUT.sha256")
    if command -v sha256sum >/dev/null 2>&1; then
        got=$(sha256sum "$OUT" | awk '{print $1}')
    else
        got=$(shasum -a 256 "$OUT" | awk '{print $1}')
    fi
    [ "$want" = "$got" ] && ok "sha256 sidecar matches" \
        || bad "sha256 sidecar mismatch ($want vs $got)"
else
    bad "sha256 sidecar missing"
fi
python3 - "$OUT" <<'PYEOF' && ok "IPA layout Payload/*.app + exec bit" || bad "IPA layout/exec bit"
import sys, zipfile
with zipfile.ZipFile(sys.argv[1]) as z:
    names = z.namelist()
    assert "Payload/TheGoodPirateFull.app/Info.plist" in names, names
    info = z.getinfo("Payload/TheGoodPirateFull.app/TheGoodPirateFull")
    assert (info.external_attr >> 16) & 0o111, oct(info.external_attr >> 16)
PYEOF

# 2. Dry-run from .ipa input (round-trip the output of test 1).
expect_exit 0 "dry-run .ipa input packages" \
    "$PKG" --dry-run --output "$WORK/roundtrip.ipa" "$OUT"

# 3. Data-less rejections (each must exit 4 and produce no output).
for poison in game msl shaders sidecar keys; do
    rm -rf "$WORK/Poison.app"; make_app "$WORK/Poison.app"
    case "$poison" in
        game)    mkdir -p "$WORK/Poison.app/game"
                 printf x > "$WORK/Poison.app/game/AC4BFSP.exe" ;;
        msl)     mkdir -p "$WORK/Poison.app/msl"
                 printf x > "$WORK/Poison.app/msl/ps_1.msl" ;;
        shaders) printf x > "$WORK/Poison.app/ps_2.msl" ;;
        sidecar) printf x > "$WORK/Poison.app/astc_phase38_sidecar.bin" ;;
        keys)    printf x > "$WORK/Poison.app/pipeline_keys.bin" ;;
    esac
    rm -f "$WORK/poison-out.ipa"
    expect_exit 4 "data-less rejects: $poison" \
        "$PKG" --dry-run --output "$WORK/poison-out.ipa" "$WORK/Poison.app"
    [ ! -e "$WORK/poison-out.ipa" ] \
        && ok "no output on rejection: $poison" \
        || bad "output produced despite rejection: $poison"
done

# 3b. Unexpanded Xcode placeholders are refused (LiveContainer maps the
# literal $(PRODUCT_BUNDLE_IDENTIFIER).app/$(EXECUTABLE_NAME) path).
rm -rf "$WORK/Placeholder.app"; make_app "$WORK/Placeholder.app"
python3 - "$WORK/Placeholder.app/Info.plist" <<'PYEOF'
import plistlib, sys
with open(sys.argv[1], "rb") as f:
    plist = plistlib.load(f)
plist["CFBundleIdentifier"] = "$(PRODUCT_BUNDLE_IDENTIFIER)"
plist["CFBundleExecutable"] = "$(EXECUTABLE_NAME)"
with open(sys.argv[1], "wb") as f:
    plistlib.dump(plist, f)
PYEOF
rm -f "$WORK/placeholder-out.ipa"
expect_exit 2 "unexpanded plist placeholders refused" \
    "$PKG" --dry-run --output "$WORK/placeholder-out.ipa" \
    "$WORK/Placeholder.app"
[ ! -e "$WORK/placeholder-out.ipa" ] \
    && ok "no output on placeholder rejection" \
    || bad "output produced despite placeholder rejection"

# 4. Entitlements gate: file without the claim is refused (exit 2).
printf '<?xml version="1.0"?><plist version="1.0"><dict/></plist>\n' \
    > "$WORK/empty.entitlements"
expect_exit 2 "entitlements without increased-memory-limit refused" \
    "$PKG" --dry-run --entitlements "$WORK/empty.entitlements" \
    "$WORK/TheGoodPirateFull.app"

# 5. Non-arm64 executable is refused (exit 2).
rm -rf "$WORK/X86.app"; make_app "$WORK/X86.app"
python3 - "$WORK/X86.app/TheGoodPirateFull" <<'PYEOF'
import struct, sys
with open(sys.argv[1], "r+b") as f:
    f.seek(4); f.write(struct.pack("<I", 0x01000007))  # CPU_TYPE_X86_64
PYEOF
expect_exit 2 "x86_64 executable refused" \
    "$PKG" --dry-run "$WORK/X86.app"

# 6. Output == input refused; missing input refused.
expect_exit 2 "output overwriting input refused" \
    "$PKG" --dry-run --output "$OUT" "$OUT"
expect_exit 2 "missing input refused" \
    "$PKG" --dry-run "$WORK/nope.app"

# 7. Real run: on Linux/no-codesign it must fail clearly (exit 3) and
#    produce nothing; on macOS it must sign + verify for real.
rm -f "$WORK/real.ipa"
if [ "$(uname -s)" = "Darwin" ] && command -v codesign >/dev/null 2>&1; then
    expect_exit 0 "real ad-hoc sign on macOS" \
        "$PKG" --output "$WORK/real.ipa" "$WORK/TheGoodPirateFull.app"
    grep -q "increased-memory-limit" "$WORK/last.log" \
        && ok "signed entitlements verified in log" \
        || bad "entitlements verification missing from log"
else
    expect_exit 3 "real run without macOS/codesign fails clearly" \
        "$PKG" --output "$WORK/real.ipa" "$WORK/TheGoodPirateFull.app"
    grep -qi "macOS" "$WORK/last.log" \
        && ok "environment failure names macOS" \
        || bad "environment failure message unclear"
    [ ! -e "$WORK/real.ipa" ] \
        && ok "no output on environment failure" \
        || bad "output produced despite environment failure"
fi

echo "test_package_ipa: $PASS passed, $FAIL failed"
[ "$FAIL" -eq 0 ]
