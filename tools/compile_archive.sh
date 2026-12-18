#!/bin/bash
# Phase40 Track C: resumable arm64 -O1 compile of lifted chunks.
# Derived chunks/objects stay local (build/ is gitignored); never push.
#
# Usage:
#   tools/compile_archive.sh [name ...]     # names: table, chunk0..chunk63
#   (no names = table + all 64 chunks, ascending source size)
# Env:
#   JOBS=1        parallel compiles (default 1: 1.5 CPU / 6 GB VM,
#                 ~0.7-1.1 GB RSS per chunk -> serial is the bound)
#   BUDGET_S=0    stop starting new chunks after this many seconds
#                 (0 = no budget; serial mode only)
#   OUT=build/archive-arm64
#
# Resumable: a chunk is skipped only if its object exists AND the
# manifest row's source sha256 + object size still match. Compiles go
# to a temp object and are renamed into place, so a killed run never
# leaves a partial object that looks done. Nothing is ever deleted
# except this script's own temp files.
set -u
cd "$(dirname "$0")/.." || exit 1

OUT="${OUT:-build/archive-arm64}"
JOBS="${JOBS:-1}"
BUDGET_S="${BUDGET_S:-0}"
MANIFEST="$OUT/manifest.tsv"
mkdir -p "$OUT"

# Pinned recipe (phase38/39 measured): clang 23, arm64-apple-ios14.0,
# SDK-less shim headers. Any change here invalidates skip-done via
# the recipe stamp below.
CLANG="${CLANG:-clang}"
CFLAGS="--target=arm64-apple-ios14.0 -DAC4_IOS_SHIM -Itools/ios-shim -Isrc/runtime -O1 -g0 -w -fno-strict-aliasing -fwrapv"
RECIPE="$($CLANG --version | head -1) | $CFLAGS"
STAMP="$OUT/recipe.txt"
if [ -f "$STAMP" ] && [ "$(cat "$STAMP")" != "$RECIPE" ]; then
  echo "RECIPE CHANGED since existing objects; refusing to mix." >&2
  echo "  old: $(cat "$STAMP")" >&2
  echo "  new: $RECIPE" >&2
  echo "Use a fresh OUT dir for a new recipe." >&2
  exit 2
fi
printf '%s\n' "$RECIPE" > "$STAMP"

src_of() { if [ "$1" = table ]; then echo build/boot/boot_fns.c;
           else echo "build/boot/boot_fns_${1#chunk}.c"; fi; }
obj_of() { echo "$OUT/$1.o"; }

# done? $1=name $2=src_sha256
is_done() {
  local obj; obj="$(obj_of "$1")"
  [ -f "$obj" ] && [ -f "$MANIFEST" ] || return 1
  awk -F'\t' -v n="$1" -v h="$2" -v s="$(stat -c%s "$obj")" \
    '$1==n && $4==h && $6==s && $10==0 {found=1} END{exit !found}' \
    "$MANIFEST"
}

compile_one() {
  local name="$1" src obj tmp sha src_bytes
  src="$(src_of "$name")"; obj="$(obj_of "$name")"
  tmp="$OUT/.tmp.$name.$$.o"
  if [ ! -f "$src" ]; then echo "MISSING $name $src" >&2; return 1; fi
  sha="$(sha256sum "$src" | cut -d' ' -f1)"
  src_bytes="$(stat -c%s "$src")"
  if is_done "$name" "$sha"; then
    echo "SKIP $name (done, src sha256 match)"
    return 0
  fi
  echo "BUILD $name src=$src_bytes $(date -u +%H:%M:%S)"
  # python3 wrapper: wall time + child ru_maxrss (no /usr/bin/time here)
  local result
  result="$(python3 - "$CLANG" $CFLAGS -c "$src" -o "$tmp" 2>"$OUT/$name.stderr" <<'PY'
import resource, subprocess, sys, time
t0 = time.time()
rc = subprocess.run(sys.argv[1:]).returncode
wall = time.time() - t0
rss_kb = resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss
print(f"{rc} {wall:.1f} {rss_kb}")
PY
)"
  local rc wall rss_kb
  read -r rc wall rss_kb <<< "$result"
  if [ "$rc" != 0 ] || [ ! -f "$tmp" ]; then
    echo "FAIL $name rc=$rc (see $OUT/$name.stderr)" >&2
    rm -f "$tmp"
    printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' \
      "$name" "$src" "$src_bytes" "$sha" "$obj" 0 "$wall" "$rss_kb" \
      "$(date -u +%Y-%m-%dT%H:%M:%SZ)" "$rc" compiled >> "$MANIFEST"
    return 1
  fi
  mv "$tmp" "$obj"
  local obj_bytes; obj_bytes="$(stat -c%s "$obj")"
  # manifest: name src src_bytes src_sha256 obj obj_bytes wall_s
  #           maxrss_kb finished_utc rc provenance
  printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' \
    "$name" "$src" "$src_bytes" "$sha" "$obj" "$obj_bytes" "$wall" \
    "$rss_kb" "$(date -u +%Y-%m-%dT%H:%M:%SZ)" 0 compiled >> "$MANIFEST"
  echo "DONE $name obj=$obj_bytes wall=${wall}s rss_kb=$rss_kb"
}

if [ "${1:-}" = "--one" ]; then compile_one "$2"; exit $?; fi

# Build the work list.
if [ "$#" -gt 0 ]; then
  NAMES=("$@")
else
  NAMES=(table)
  while read -r _ f; do
    n="$(basename "$f" .c)"; NAMES+=("chunk${n#boot_fns_}")
  done < <(stat -c '%s %n' build/boot/boot_fns_*.c | sort -n)
fi

echo "archive compile: ${#NAMES[@]} TUs, JOBS=$JOBS BUDGET_S=$BUDGET_S OUT=$OUT"
echo "recipe: $RECIPE"
START=$(date +%s)
FAIL=0
if [ "$JOBS" -gt 1 ]; then
  printf '%s\n' "${NAMES[@]}" | \
    xargs -P "$JOBS" -I{} "$0" --one {} || FAIL=1
else
  for name in "${NAMES[@]}"; do
    if [ "$BUDGET_S" -gt 0 ]; then
      elapsed=$(( $(date +%s) - START ))
      if [ "$elapsed" -ge "$BUDGET_S" ]; then
        echo "BUDGET reached (${elapsed}s >= ${BUDGET_S}s); stopping, resumable."
        break
      fi
    fi
    compile_one "$name" || FAIL=1
  done
fi
echo "elapsed $(( $(date +%s) - START ))s fail=$FAIL"
echo "objects: $(ls "$OUT"/*.o 2>/dev/null | wc -l) total_bytes=$(du -cb "$OUT"/*.o 2>/dev/null | tail -1 | cut -f1)"
exit "$FAIL"
