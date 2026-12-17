#!/bin/bash
# Phase 20 track B: selective hot-chunk clang -O1 harness build.
#
# Why: phase 19 proved the 0x837 group deserialize (13,146 sub-entries)
# is host-speed bound in -O0 lifted code (200-400ms/sub-entry). The hot
# deserialize call graph is spread over many of the 64 boot_fns chunks
# (bucket = ((va-0x400000)>>4)%64), so this recompiles only the chunks
# containing the measured hot set with clang -O1 and links them with the
# existing shared -O0 objects for the remaining chunks. Nothing in
# build/boot/ is written; all output goes to build/boot-fast20/ so this
# never collides with a parallel track using boot_iterate.sh defaults.
#
# Hot chunks (default) = union of:
#   task set      a5b4f0(15) a1f160(22) a0be50(37) 9fbda0(26) a50b70(55)
#   phase19 hot18 a0be50 a2d0a0(10) a4b2a0(42) 9ee260(38) a42140(20)
#                 a2a8d0(13) a0bb40(52) a4b7f0(63) a4e710(49) a53960(22)
#                 a1f160 a1e8d0(13) a076f0(47) a1dc00(0) a5b4f0
#                 a094d0(13) 9fdc07(0) a49820(2)
#   deser spine   a53a50(37) a412c0(44) a4e490(9) a05770(55) 9f0990(25)
#                 a27840(4) 8175c0(28, 226/309 slow calls) d587f0(63)
#                 ac6580(24)
#   => 0 2 4 9 10 13 15 20 22 24 25 26 28 37 38 42 44 47 49 52 55 60 63
#      (60 = a1e3c0 iterator; included via spine check, cheap insurance)
#
# Flags: clang -O1 -g0 -w -fno-strict-aliasing -fwrapv
#   (-fno-strict-aliasing/-fwrapv keep lifted-code semantics that -O0
#    implicitly relied on; measured chunk15: 98s, 605MB peak RSS,
#    4.35MB obj vs 7.82MB -O0. gcc -O1 was worse: 114s/1.45GB on
#    chunk22, so clang only. Do NOT use gcc -O2: >2min/795MB, phase 19.)
# Runtime TUs (src/runtime/*.c) are also clang -O1: ac4_call dispatch +
# DESER19 counters run per lifted call. They are compiled from a
# snapshot copied into the output dir at build start, so a parallel
# track editing src/runtime/* mid-build cannot produce a mixed harness;
# snapshot md5s are recorded in runtime-snap.md5. Re-run this script to
# pick up newer runtime sources. Chunk TUs still include the live
# src/runtime/cpu.h + runtime.h (relative include); if those headers
# change, delete build/boot-fast20/obj_fast_*.o* and rebuild.
#
# Env:
#   AC4_FAST_CHUNKS="15 22 ..."  override hot chunk list
#   AC4_FAST_ALL=1               -O1 all 64 chunks (full build; ~64x90s
#                                serial, hash-skipped on re-runs)
#   AC4_FAST_JOBS=N              parallel compiles (default 2; each clang
#                                peaks ~0.6GB RSS, keep <=2 on this host)
#   AC4_FAST_BASELINE=1          also link boot_harness_o0_20: same
#                                runtime snapshot at gcc -O0 + all shared
#                                -O0 chunk objects, for A/B measurement
#   AC4_FAST_OUT=dir             output dir (default build/boot-fast20)
#
# Parent long-run invocation (after this build):
#   AC4_D3D_QUIET=1 AC4_TRACE_DESER19=1 AC4_TRACE_IMPORTS=1 \
#   AC4_COLLECT_UNKNOWN=build/boot-fast20/unknown_vas.txt \
#   AC4_PRESENT_CAP=<cap> timeout <secs> \
#     ./build/boot-fast20/boot_harness_fast > build/boot/trace20_*.log 2>&1
set -u
cd ~/workspace/ac4-ios || exit 1
OUT=${AC4_FAST_OUT:-build/boot-fast20}
JOBS=${AC4_FAST_JOBS:-2}
CFLAGS="-O1 -g0 -w -fno-strict-aliasing -fwrapv"
if [ "${AC4_FAST_ALL:-0}" = "1" ]; then
  CHUNKS=$(seq 0 63)
else
  CHUNKS=${AC4_FAST_CHUNKS:-"0 2 4 9 10 13 15 20 22 24 25 26 28 37 38 42 44 47 49 52 55 60 63"}
fi
# Storage guard (Hamza 100GB limit) before heavy output.
bytes=$(~/workspace/storage-guard.sh) || { echo "STORAGE GUARD: workspace $bytes >= 100GB, stop"; exit 1; }
echo "storage guard ok: workspace $bytes bytes; out=$OUT jobs=$JOBS chunks: $CHUNKS"
mkdir -p "$OUT/runtime-snap"
cp src/runtime/*.c src/runtime/*.h "$OUT/runtime-snap/"
md5sum "$OUT"/runtime-snap/* src/runtime/cpu.h src/runtime/runtime.h > "$OUT/runtime-snap.md5"
echo "runtime snapshot: $(md5sum "$OUT/runtime-snap.md5" | cut -d' ' -f1)"

compile_one() { # src obj cc flags...
  local src=$1 obj=$2; shift 2
  local key="$* $(md5sum "$src" | cut -d' ' -f1)"
  if [ -f "$obj" ] && [ "$(cat "$obj.key" 2>/dev/null)" = "$key" ]; then
    echo "skip $obj (unchanged)"; return 0
  fi
  local t0=$(date +%s)
  "$@" -Isrc/runtime -c "$src" -o "$obj.tmp" || { echo "FAIL $src"; return 1; }
  mv "$obj.tmp" "$obj"; echo "$key" > "$obj.key"
  echo "built $obj $(( $(date +%s) - t0 ))s $(stat -c%s "$obj") bytes"
}
export -f compile_one
export CFLAGS OUT

# 1) Hot chunks, clang -O1, bounded parallelism.
echo "$CHUNKS" | tr ' ' '\n' | xargs -P "$JOBS" -I{} bash -c \
  'compile_one build/boot/boot_fns_{}.c "$OUT/obj_fast_chunk{}.o" clang $CFLAGS' || exit 1

# 2) Runtime TUs from snapshot, clang -O1 (small, serial).
RUNTIME="boot_main runtime kernel32 imports bootshims d3d11trace loader threads input_state audio_backend"
cp src/metal/metal_backend.c src/metal/metal_format.c src/metal/metal_backend.h src/metal/astc_sidecar.c src/metal/astc_sidecar.h "$OUT/runtime-snap/"
for f in $RUNTIME; do
  compile_one "$OUT/runtime-snap/$f.c" "$OUT/obj_fast_runtime_$f.o" clang $CFLAGS || exit 1
done
compile_one "$OUT/runtime-snap/metal_backend.c" "$OUT/obj_fast_runtime_metal_backend.o" clang $CFLAGS || exit 1
compile_one "$OUT/runtime-snap/metal_format.c" "$OUT/obj_fast_runtime_metal_format.o" clang $CFLAGS || exit 1
compile_one "$OUT/runtime-snap/astc_sidecar.c" "$OUT/obj_fast_runtime_astc_sidecar.o" clang $CFLAGS || exit 1

# 3) Object list: fast objects for hot chunks + runtime; shared -O0
#    objects for the rest. Verify each shared object still matches its
#    source md5; if a parallel relift made it stale, compile that chunk
#    at gcc -O0 into OUT instead of touching build/boot/.
is_hot() { case " $CHUNKS " in *" $1 "*) return 0;; *) return 1;; esac; }
OBJS=""
for f in $RUNTIME; do OBJS="$OBJS $OUT/obj_fast_runtime_$f.o"; done
OBJS="$OBJS $OUT/obj_fast_runtime_metal_backend.o $OUT/obj_fast_runtime_metal_format.o $OUT/obj_fast_runtime_astc_sidecar.o"
# boot_fns.c function table (shared if fresh, else local -O0)
tbl=build/boot/obj_build_boot_boot_fns.c.o
if [ -f "$tbl" ] && [ "$(cat $tbl.md5 2>/dev/null)" = "$(md5sum build/boot/boot_fns.c | cut -d' ' -f1)" ]; then
  OBJS="$OBJS $tbl"
else
  compile_one build/boot/boot_fns.c "$OUT/obj_fast_table.o" gcc -O0 -g0 -w || exit 1
  OBJS="$OBJS $OUT/obj_fast_table.o"
fi
for i in $(seq 0 63); do
  if is_hot $i; then OBJS="$OBJS $OUT/obj_fast_chunk$i.o"; continue; fi
  o=build/boot/obj_build_boot_boot_fns_$i.c.o
  if [ -f "$o" ] && [ "$(cat $o.md5 2>/dev/null)" = "$(md5sum build/boot/boot_fns_$i.c | cut -d' ' -f1)" ]; then
    OBJS="$OBJS $o"
  else
    echo "shared chunk $i object stale/missing; compiling local -O0 copy"
    compile_one build/boot/boot_fns_$i.c "$OUT/obj_o0_chunk$i.o" gcc -O0 -g0 -w || exit 1
    OBJS="$OBJS $OUT/obj_o0_chunk$i.o"
  fi
done

# 4) Link fast harness (explicit object list, never a shared glob).
t0=$(date +%s)
gcc -rdynamic -o "$OUT/boot_harness_fast" $OBJS -lpthread -lm || exit 1
echo "linked $OUT/boot_harness_fast $(( $(date +%s) - t0 ))s $(stat -c%s "$OUT/boot_harness_fast") bytes"

# 5) Optional same-snapshot -O0 baseline harness for A/B measurement.
if [ "${AC4_FAST_BASELINE:-0}" = "1" ]; then
  BOBJS=""
  for f in $RUNTIME; do
    compile_one "$OUT/runtime-snap/$f.c" "$OUT/obj_o0_runtime_$f.o" gcc -O0 -g0 -w || exit 1
    BOBJS="$BOBJS $OUT/obj_o0_runtime_$f.o"
  done
  compile_one "$OUT/runtime-snap/metal_backend.c" "$OUT/obj_o0_runtime_metal_backend.o" gcc -O0 -g0 -w || exit 1
  compile_one "$OUT/runtime-snap/metal_format.c" "$OUT/obj_o0_runtime_metal_format.o" gcc -O0 -g0 -w || exit 1
  compile_one "$OUT/runtime-snap/astc_sidecar.c" "$OUT/obj_o0_runtime_astc_sidecar.o" gcc -O0 -g0 -w || exit 1
  BOBJS="$BOBJS $OUT/obj_o0_runtime_metal_backend.o $OUT/obj_o0_runtime_metal_format.o $OUT/obj_o0_runtime_astc_sidecar.o"
  for o in $OBJS; do
    case "$o" in
      *obj_fast_runtime_*|*obj_fast_chunk*) ;;
      *) BOBJS="$BOBJS $o" ;;
    esac
  done
  for i in $(seq 0 63); do
    if is_hot $i; then
      o=build/boot/obj_build_boot_boot_fns_$i.c.o
      if [ -f "$o" ] && [ "$(cat $o.md5 2>/dev/null)" = "$(md5sum build/boot/boot_fns_$i.c | cut -d' ' -f1)" ]; then
        BOBJS="$BOBJS $o"
      else
        compile_one build/boot/boot_fns_$i.c "$OUT/obj_o0_chunk$i.o" gcc -O0 -g0 -w || exit 1
        BOBJS="$BOBJS $OUT/obj_o0_chunk$i.o"
      fi
    fi
  done
  gcc -rdynamic -o "$OUT/boot_harness_o0_20" $BOBJS -lpthread -lm || exit 1
  echo "linked $OUT/boot_harness_o0_20 $(stat -c%s "$OUT/boot_harness_o0_20") bytes"
fi
echo "fast build done: $OUT/boot_harness_fast"
