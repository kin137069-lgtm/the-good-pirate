# Phase93 — six-hour fix round 20 (deferred/command lists, state cache, COM refcounts, query/occlusion, fence/event, Map flags, NO IPA)
Started 2026-12-22 ~01:02 UTC. No IPA before 03:25 UTC Dec 22;
no Drive/artifact download, device unproven. Storage
98.18GB/100GB. Base round19c 963f4f0.
Guarded paths untouched: sound/menu/control/all-shader build,
present bound2, clears, guest-Low values, archive identity,
ring, fx>=1 dispatch path. Derived data never public
(census aggregates only; sidecar/MSL/game data local).

## Proven defects fixed
1. ExecuteCommandList deep-copied the whole vector<Cmd>
   (every hs/words/bytes vector) per execute, and
   RestoreState deep-copied the executing log. Lists are
   shared_ptr now, replayed in place; restore moves the
   log out before the state copy.
2. FinishCommandList on the immediate context stored the
   empty log and RESET immediate state (all bindings lost).
   Now counted, empty list stored, state kept.
   ExecuteCommandList on a deferred context replayed with
   encode=true (encoded at record time); now counted, not
   encoded. Record-cap whole-log clear counted (was silent
   tail-only replay).
3. Depth/sampler state creates made a new MTL state per
   create; D3D11 runtime dedups identical descs. Exact-words
   cache (cap 4096 distinct, bypass counted); per-create
   sampler census extracted so cache hits count identically.
4. GetDevice/GetImmediateContext returned the singleton
   without AddRef: guest Releases walked ref toward 0 on a
   live device/context. Existing-singleton returns AddRef.
5. Query GetData was ready+zeroed for every type: occlusion
   read 0 samples (fully occluded), event BOOL false with
   S_OK, timestamp-disjoint frequency 0. GetDataSize was
   generic S_OK=0. Now Begin/End state tracked, not-ended =
   S_FALSE, values by type (event/predicate TRUE, SO
   overflow FALSE, occlusion visible, timestamp ns,
   disjoint 1GHz), exact data sizes.
6. IDXGIDevice1::EnqueueSetEvent never signalled the guest
   event (wait hang). Now flush + signal via kernel32
   helper, invalid handle = E_INVALIDARG counted.
7. Map flags dropped, texture Map decoded mip=sub%levels
   and ignored slice (array/cube slice maps staged slice
   0). Slice decoded; DO_NOT_WAIT/invalid-type/deferred/
   bad-type/buffer-sub/unknown-flags censused. Map never
   blocks here, so DO_NOT_WAIT needs no WAS_STILL_DRAWING.

## Census (verdict def20=, 40 fields, cumulative)
Deferred finish/empty/immediate, replay cmds, unknown/
on-deferred executes, restore, truncations, max list cmds;
state-cache hit/miss/distinct/bypass; COM singleton
AddRefs; query creates by class, Begin/End/GetData/
not-ready/DO_NOT_FLUSH/GetDataSize; fence enqueue/
signalled/invalid, Flush, WaitForVBlank; Map DO_NOT_WAIT/
invalid-type/unknown-flags, deferred + bad-type there,
texture slice>0, buffer sub!=0.
Pure helpers in metal_backend.h: query_data_size/bucket/
bool_value, map_flag_mask/type_valid/deferred_ok,
sub_decode, state_key_hash.

## Host tests
metal_backend_test PASS (round20 helper matrix + portable
state-cache/deferred/map/note20 parity); astc_sidecar_test
PASS; dxbc2msl_test.py PASS; d3d11trace + kernel32 syntax
clean; AC4Perf def20 format/args 40/40; shim clang++-23
-fblocks syntax clean (0 errors). Real SDK = CI proof.

## CI / commit
Round20 commit pushed; CI dispatched and checked once
(batched, no artifact download). Results reported to
parent.

## Open list (numbered)
1. CI result round20 (real-SDK shared_ptr/state-cache).
2. Device judges def20: statecache hit share = duplicate
   state churn removed, imm/ondef/unk/trunc expected 0,
   query class mix + notready (S_FALSE path exercised?),
   fence signalled vs enqueue, mapflag/deferred counts,
   texslice>0 = slice maps that staged wrong slice.
3. Final after 03:25 UTC only: version bump, phase93
   packaging from final CI objects, IPA, verify, Drive
   replace same file, numbered test matrix.
4. Still open unproven: real occlusion/timestamp GPU
   queries (values synthetic), Cmd small-buffer allocs
   (hs/words vectors per recorded command), deferred
   record-time state replay double-apply, predication
   encoding, GetBuffer fresh-object identity.
