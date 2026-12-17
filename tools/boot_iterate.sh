#!/bin/bash
# Iterate: lift closure -> compile (hash-skip unchanged chunks) -> run ->
# unknown VAs batch-seeded (tools/bulk_seed.py) and loop.
#
# Phase 12 batch discovery (default): the harness runs with
# AC4_COLLECT_UNKNOWN=build/boot/unknown_vas.txt; every thread that hits
# an unlifted indirect target records its VA there and parks (never
# fake-executes), so one run surfaces every concurrently reachable
# unknown VA instead of aborting on the first. All collected VAs are
# bulk-seeded in one go; only hash-changed chunks recompile.
# Set AC4_BATCH=0 for the old abort-on-first-unknown behaviour.
# A clean bounded exit is Present cap (exit 42) with no new unknown VAs.
# Phase 20: AC4_FAST=1 delegates compile+link to tools/build_fast.sh
# (selective hot-chunk clang -O1, output build/boot-fast20/, shared
# build/boot objects untouched) and runs boot_harness_fast. Default
# (unset) is the original gcc -O0 path, unchanged.
cd ~/workspace/ac4-ios || exit 1
HARNESS=./build/boot/boot_harness
[ "${AC4_FAST:-0}" = "1" ] && HARNESS=./build/boot-fast20/boot_harness_fast
prev_batch=""
for i in $(seq 1 ${1:-8}); do
  echo "=== iterate $i $(date +%T) ==="
  python3 tools/boot_lift.py || exit 1
  if [ "${AC4_FAST:-0}" = "1" ]; then
    bash tools/build_fast.sh || exit 1
  else
  FILES="src/runtime/boot_main.c src/runtime/runtime.c src/runtime/kernel32.c src/runtime/imports.c src/runtime/bootshims.c src/runtime/d3d11trace.c src/metal/metal_backend.c src/metal/metal_format.c src/metal/astc_sidecar.c src/runtime/loader.c src/runtime/threads.c src/runtime/input_state.c src/runtime/audio_backend.c build/boot/boot_fns.c $(ls build/boot/boot_fns_*.c 2>/dev/null)"
  changed=""
  for f in $FILES; do
    o="build/boot/obj_$(echo $f | tr / _).o"; h="$o.md5"
    sum=$(md5sum "$f" | cut -d' ' -f1)
    if [ ! -f "$o" ] || [ "$(cat $h 2>/dev/null)" != "$sum" ]; then
      changed="$changed $f"
    fi
  done
  if [ -n "$changed" ]; then echo "compile:$changed"
    echo $changed | tr ' ' '\n' | xargs -P 2 -I{} sh -c 'gcc -O0 -g0 -w -Isrc/runtime -Isrc/metal -c {} -o build/boot/obj_$(echo {} | tr / _).o && md5sum {} | cut -d" " -f1 > build/boot/obj_$(echo {} | tr / _).o.md5' || exit 1
  fi
  gcc -rdynamic -o build/boot/boot_harness build/boot/obj_*.o -lpthread -lm || exit 1
  fi
  rm -f build/boot/unknown_vas.txt
  if [ "${AC4_BATCH:-1}" != "0" ]; then
    AC4_COLLECT_UNKNOWN=build/boot/unknown_vas.txt \
    AC4_TRACE_IMPORTS=${AC4_TRACE_IMPORTS:-1} AC4_PRESENT_CAP=${AC4_PRESENT_CAP:-0} \
    timeout ${AC4_TIMEOUT:-60} $HARNESS > build/boot/trace.log 2>&1
  else
    AC4_TRACE_IMPORTS=${AC4_TRACE_IMPORTS:-1} AC4_PRESENT_CAP=${AC4_PRESENT_CAP:-0} \
    timeout ${AC4_TIMEOUT:-60} $HARNESS > build/boot/trace.log 2>&1
  fi
  rc=$?
  echo "harness exit=$rc trace lines=$(wc -l < build/boot/trace.log)"
  grep -E "Present #|PRESENT CAP|unknown VA|collect:" build/boot/trace.log | tail -8
  # Collect unknown VAs: batch file first, else trace scrape (old mode).
  vas=""
  if [ -f build/boot/unknown_vas.txt ]; then
    vas=$(awk '{print $1}' build/boot/unknown_vas.txt | sort -u)
  fi
  if [ -z "$vas" ]; then
    vas=$(grep -oE 'unknown VA 0x[0-9a-f]*' build/boot/trace.log | awk '{print $3}' | sort -u)
  fi
  vas=$(echo "$vas" | grep -v '^0x00000000$' || true)
  if [ -z "$vas" ]; then
    if [ "$rc" = "42" ]; then echo "clean bounded Present-cap exit, no unknown VAs; done";
    else echo "no unknown VA (exit=$rc); stop"; fi
    break
  fi
  batch=$(echo "$vas" | tr '\n' ' ')
  echo "unknown VA batch ($(echo "$vas" | wc -l)):$batch"
  if [ "$batch" = "$prev_batch" ]; then
    echo "same batch still unknown after seeding; stop"; break
  fi
  prev_batch="$batch"
  # bulk_seed.py takes multiple targets and seeds vtable neighbourhoods.
  python3 tools/bulk_seed.py $vas
done
