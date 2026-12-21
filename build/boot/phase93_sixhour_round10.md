# Phase93 — six-hour fix round 10 (translator/building, NO IPA)
Started 2026-12-21 ~23:39 UTC. No IPA before 03:25 UTC Dec 22;
code+host/CI only, Drive untouched, artifact NOT downloaded,
device unproven. Storage 98.15GB/100GB (own trash only, nothing
deleted). Rounds 1-9 f3b1f94..8084fab.
CI: round8 50926316647 still QUEUED at checks; round9 8084fab
pushed this round, dispatch 50927257221 verify_msl=false FAILED
compile: MTLVertexFormatUInt1010102 does not exist in real SDK
(round8 packed vertex formats; shim invented the enum). Fixed
below + shim corrected. Guard sound/menu/control/census/14194/
save/guest-Low/Bink/content/input fixes. Derived MSL local only,
never pushed (39 files regenerated in build/data/msl_all).

## 1. Translator census (all 14223 DXBC, bundled 14194)
vs8537 ps5591 cs66 gs9 hs7 ds13. Unsupported insns 0.
- sample22784 sample_l47018 sample_c72(dim8) sample_c_lz87778
  (dim3 85962 + dim8 1816, in-flow 87084, in-loop 51);
  gather4 36 gather4_c16 (all dim3); ld185 ld_ms1225
  resinfo1117 (mip imm0 all); deriv 958 ALL flow0/loop0
  (coarse/fine 1+1+1+1 in c89f655c); discard6889 all PS nz
  scalar; sync21 all CS flags3; imm_atomic_iadd33 only atomic;
  structured ld154/store64, raw ld1/store3; bufinfo2.
- Absent classes (0): sample_b/d, gather_po*, lod, sample_pos/
  info, countbits/firstbit/ubfe/ibfe/uaddc/usubb/msad/swapc,
  non-imm atomic_*, imm_atomic_alloc/consume/cmp_exch,
  min-precision operands. f16tof32 4 f32tof16 12 exact.
- Dims present: sample 2d/3d/cube, sample_l 2d/3d/cube/2darray,
  sample_c(_lz) 2d/2darray, ld 2d/3d/2darray, ld_ms 2dms/
  2dmsarray, resinfo 2d/2dms. No 1d/cubearray/ms-sample forms.
- Integer: ishl2321 (mask &31 exact) ishr13 ushr11 imul6534
  hi/lo mulhi, udiv51 div0-exact, bfi10 per-component.
  ftoi1241/ftou31: Metal conversion overflow/NaN left as-is
  (ARM fcvt saturates/NaN->0, D3D-defined; changing 1272 sites
  unproven, noted open).

## 2. Translator fixes (proven, regen ONLY affected: 39 files)
Regen: compare-translate all 14194, write changed only:
cs26 vs7 ps6 changed, 14155 byte-identical, structure verify
14194 pass/0 fail, bytes 170775792 -> 170803893 (+28101).
Manifest build/data/msl_all/shader_manifest.txt sha256
3a5ca4ad... (count+bytes+content hash; translate_all writes it).
1. Gather: resource swizzle permutes gathered texels (MS asm
   doc), sampler select_component picks channel. Old code
   ignored both: 6 gather4 t.yxzw in 217ed043/831e697c PS read
   texel order swapped. Now _res_swizzle applied gather/
   gather_c; component::x/y/z/w emitted when sampler select
   non-x (census all .x, so no churn there).
2. Structured/raw bounds ulong: idx*stride+off in uint wrapped
   past 4GB back into bounds (wrong element, not D3D OOB 0).
   Callers widen before multiply; _byte_load/store ulong guard.
3. TGSM bounds: loads/stores/atomics were unchecked vs declared
   size. Bound = declared bytes (raw payload / structured
   count*stride); float4 fast path clamp (load) / guard (store).
4. imm_atomic OOB: phase77 clamped onto LAST valid uint =
   corrupts a counter UAV (rain counter is last word of 8B).
   Now dropped, dest 0, ulong index, TGSM bounded.
   imm_atomic_cmp_exch exact form added (census 0).
5. sample_c_lz LOD: plain sample_compare = implicit LOD, no
   level overload on A13 (ANGLE feature is newer families).
   Exact iff cmp sampler lodMaxClamp==0 or depth mips==1
   (shadow atlas mips1 proven round4). No guessed sampler
   variant; runtime counter cmp_lod (below) judges device.
   Derivatives uniform-flow proven census; coarse/fine plain
   dfdx/dfdy kept (no MSL coarse/fine; SPIRV-Cross same map).
   Discard exact. Sync flags3 = threadgroup barrier exact;
   no UAV-barrier flags in census. Array/cube forms present
   audited exact (sample_l cube/array arg order, sample_c
   array). Half/min-precision absent except RAINDROP/RIPPLE
   index caveat x8.
Host test src/metal/dxbc2msl_test.py PASS (real gather/rain/
TGSM files + synthetic bounds).

## 3. Shader building / archive
- Workers4 batch512 kept (A13 2P+4E; giant-PS compile memory).
  Progress every16 + batch; UI monotonic same-stage (worker
  callbacks raced bar backwards), recipes label-only (below).
- Serialize: 28 whole-archive writes/build although VS/PS are
  never archive-added (only CS66+bake/recipe/runtime pipelines).
  archive_serialize now dirty-gated (skip+count when unchanged
  and file exists), dirty clears only on ok (centralised
  round7), size+us counters, archive bytes logged at load.
  Archive size model: descriptors ~= CS66 + bake108 + recorded
  ~674 + exact1266 + seed1022 generic (dedup/overlap unknown)
  => arch_mb verdict + add_ok/ser_ms/ser_skip judge real size
  and write cost; hit rate proxy pipe_hits vs sync_pipe +
  fncomp (library compiles archive does NOT cache).
- fail19 resume round7 audited: completed progress kept,
  marker withheld, failed compile on demand. Identity now
  folds shader_manifest.txt content (same-size MSL change
  resets resume; absent manifest = prior identity).
- Marker/version invalidation (core): shaders-done was v83
  count+bytes, archive name never changed => MSL content
  change kept stale archive compiled from old code. AC4Game
  computes identity v93r10 count+bytes+names/sizes FNV+
  manifest FNV before metal init; on change (incl first
  upgrade, no ident file) deletes archive+bake/keys/shader
  markers+resume progress, keeps .keys/.recipes. First launch
  after this build = full truthful rebuild (39 MSL changed).
- Progress UI truth: recipes prebuild ran after Building done
  100% hid label (exact<=1024+seed<=1024 compiles, no UI).
  Now label-only Building pipelines (f<0, no invented %),
  then Building done. Shader % = walk completion incl fails;
  ok/fail in bake log, marker only ok==n (guarded).

## 4. Pipeline recipes seed1022/exact1266, hits244/15
- Walk caps exact1024 + seeded1024 vs live cap384 (Low): most
  prebuilt evicted during prebuild; value is archive warming +
  fn compile cache, not live retention (LRU retains last ~384
  walked). Exact tail 242 past cap never walks: kept in file,
  exact_total counter + log now prove it vs walked.
- Compaction safe form implemented: dedupe (version,key-hash)
  keep-first, tmp+rename only when dupes exist; walk order per
  class preserved exactly. Tail kept. Variable-length v3
  (1000B/record, elems[31] mostly empty, file ~2.3MB) design
  only: not worth format risk for 2MB.
- Counters: prebuild_ms, recipes_exact_total, dupes, fncomp
  n/ms (prebuild re-parses MSL source per distinct shader;
  archive only speeds PSO creation), build_ms.
- Failed keys: pipe_fail first/last/distinct (round7) stands.

## 5. GS/HS/DS 29 skipped
gs9 (input point8/triangle1, output tri-strip9), hs7 ds13
(tessellation). Fallback: VS/PS draw without GS (points/
triangles as bound), patch/adjacency skipped round8 (garbage
geometry worse than missing). Counter split gs_fb/hsds_fb +
first fnv (old skipped_gs_hs_ds counted draws that DREW).
No emulation guessed; content degraded not black (phase74).

## 6. Re-audit rounds1-9 + CI fix
- CI round9 failure = round8 vertex format enum (above):
  DXGI25 -> MTLVertexFormatUInt (4B, packed bits in .x;
  normalized would value-convert), bytes switch fixed, shim
  enum corrected (FloatRG11B10=54/FloatRGB9E5=55 real values;
  iOS17 availability warnings only). Round8 CI still queued
  will fail same way; superseded by round10 dispatch.
- Own round10 risks: archive delete on first upgrade forces
  full rebuild (intended, MSL changed); dirty-gate serialize
  relies on add_ok dirty set (all add paths audited) + init
  dirty when archive empty/absent; recipe dedupe by key-hash
  matches record_recipe dedupe semantics; ulong bounds cost
  in 39 shaders only; gather swizzle 2 PS.
- Guarded: sound/menu/control/census/save/guest-Low/Bink,
  declared-slot binds, decoupled present, clear coalesce/
  pended, ring, ASTC budget, input merge (round9, CI pending
  beyond backend file).

## Tests
- dxbc2msl_test PASS; structure verify 14194/14194 (regen).
- metal_backend_test PASS; astc_sidecar_test PASS;
  audio_backend_test PASS; input_state_test PASS;
  pix45 self-test PASS.
- kernel32_test 554/554 fx0, 554/554 unset, 464/464
  persist0+fx0.
- Shim: metal_backend_apple.mm 0 errors (baseline 0);
  AC4Perf 23=23 (ferror-limit0 method); AC4Game errors all
  shim-missing Foundation classes in new+old code; VC UIKit
  missing (pre-existing). CI real SDK is proof.

## Changes (round10, code only, unproven on device)
1. dxbc2msl gather swizzle/component, ulong structured/TGSM
   bounds, atomic OOB drop + cmp_exch; host test; manifest
   in translate_all; 39 MSL regenerated local only.
2. Archive dirty-gated serialize + size/us/add counters;
   manifest-folded resume identity; build/prebuild timing;
   fn_compile counters; cmp sampler LOD counter; GS/HS/DS
   fallback split counters.
3. Recipe dedupe compaction + exact_total/dupes counters.
4. AC4Game MSL identity invalidation (archive+markers delete
   on change, keys/recipes kept); recipes progress label;
   VC monotonic/label-only progress; verdict build= append.
5. Round8 vertex-format CI compile fix + shim correction.
NOT done: sample_c_lz sampler variant, ftoi saturation,
recipe v3 format, GS/HS/DS emulation, sharpen/fps cap.

## Open list (numbered)
1. CI round10 dispatch result (round8 queued superseded,
   round9 failed vertex enum fixed here); artifact NOT
   downloaded, no IPA before 03:25 UTC Dec22.
2. Device after 03:25 only: first launch full rebuild
   (identity change) ok/fail vs fail19, build_ms/prebuild_ms,
   arch_mb/add_ok/ser_ms/ser_skip, fncomp, recipes_exact_
   total vs walked, cmp_lod, gs_fb/hsds_fb first fnv,
   gather PS content, rain dispatch err=0.
3. sample_c_lz only if cmp_lod>0 AND depth mips>1 proven;
   ftoi only with device NaN/overflow proof.
4. Final: bump 0.90 -> 0.91, bundle msl_all incl
   shader_manifest.txt, build IPA after 03:25 UTC.
