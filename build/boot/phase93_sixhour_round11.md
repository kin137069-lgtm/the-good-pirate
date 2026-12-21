# Phase93 — six-hour fix round 11 (runtime/threads/streaming, NO IPA)
Started 2026-12-21 ~23:48 UTC. No IPA before 03:25 UTC Dec 22;
code+host/CI only, Drive untouched, artifact NOT downloaded,
device unproven. Storage 98.146GB/100GB (own trash only,
nothing deleted). Rounds 1-10 f3b1f94..26bd745.
CI round10 50928708779 FAILED compile (45s): single error
AC4ViewController.mm:70 block-captured f assigned (round10
monotonic progress). Fixed below (local ff). Round8/9 failures
superseded. Guard sound/menu/control/census/14194/save/
guest-Low/Bink/content/input/translator fixes. Derived data
local only, never pushed.

## 1. Lifted CPU / threads / waits
- Guest waits were 1ms polls (wait_one/WFMO/WFMOEx, round6
  counted): avg +0.5ms per job handoff, ~1000 wakeups/s per
  waiter churning glock against CS/heap. FIX: one condvar on
  glock; check+sleep atomic under glock; broadcast under
  glock on SetEvent/ReleaseSemaphore/overlapped hEvent;
  thread exit broadcasts via ac4_k32_notify_waiters after
  done flag set (glock there, never under thread mtx: no
  inversion with waiter glock->t.mtx). Finite timeout via
  cond_timedwait (realtime abstime from mono remainder).
  wait_polls now counts wakeups; WFMO now counted in
  wait_calls/wait_us (was WFSO only). APCs queue same-thread
  only (file_ex_common), so alertable check-once + condvar
  sleep is exact; SleepEx alertable 1ms poll removed.
- CS Enter/Leave took glock per call just to hash-lookup
  (4.2M enters one deserialize thread, phase23): glock
  serialized all guest locking vs heap/waits. FIX lock-free
  hash hit path (slots never freed/reused, release-store
  publish, acquire-load probe; miss/create under glock).
  cs_hash was dangling after kernel32 re-init (css freed,
  hash not cleared): cleared. Counters cs_enter/contended/
  cs_wait_ms. SpinCount still ignored (condvar wake vs spin
  unproven on E-cores; contended counter judges).
- Thread priorities were a NO-OP on iOS: apply_priority
  compiled out under AC4_IOS_SHIM, host_tid Linux-only, so
  render +1 / workers -1 stored and ignored, all guest
  threads default QoS on 2P+4E. FIX Darwin QoS map
  (>=2 USER_INTERACTIVE, 1 USER_INITIATED, 0 DEFAULT,
  -1 UTILITY, <=-2 BACKGROUND) via pthread_set_qos_class_np
  / _self_np; self-apply at start + after suspend wait
  (priority set while suspended), np-apply when started.
  Counters thr_created, prio hi/lo. GetSystemInfo still
  reports 6 processors (guest worker count vs 2P+4E +
  main/render/audio oversubscription: thr_created judges,
  not changed unproven). MAX_THREADS 128, 64MB host stacks
  audited unchanged.

## 2. Forge streaming
- Guest-internal forge hash index/LZO decompression/cache
  are lifted code, not host: host can only prove read shape.
  New census: read-size histogram (<=4K/64K/256K/big),
  forge_read_calls, pck calls/MB in verdict runtime=.
- stdio default buffer (4-8KB) vs 256KB forge chunks +
  small index reads: sequential small reads = syscall each.
  FIX setvbuf 256KB on read-only (rb) handles only;
  write/save handles exact prior flushing. Per-handle flock
  (round6) interaction unchanged: same-handle seek+transfer
  serial, cross-handle parallel; overlapped completion is
  synchronous (guest-serialized queue depth), async queue
  NOT guessed: read hist + forge us/MB + read_max judge.

## 3. Wwise/audio threads
- Callback clock wait polled fixed 500us = 2000 wakeups/s
  for a 21.3ms quantum. FIX adaptive sleep: half estimated
  time to boundary, clamp [500us,5ms], fine poll only near
  boundary; stall log + ~100ms destroyed check unchanged;
  round6 bounded catch-up (8) untouched, guard sound.
- Voice/queue audit: ring 16384f, guest queue cap 4,
  desc cap 64, underrun/queue counters round6 stand;
  pck_read census (above) splits Wwise streaming share.

## 4. Memory arena (heap512+VA512 split round7)
- Freed blocks never coalesced: adjacent frees stayed split,
  fragmentation grew bump, large allocs failed/reused worse
  despite total free. FIX coalesce physically adjacent
  same-kind free blocks on release (free-list scan under
  glock; orphan entries size0, stale hash falls back to
  scan). frag=heap_free/largest_free MB in verdict.
- HeapReAlloc shrink/same always alloc+copy+free: FIX
  in-place (user size updated, HeapSize truthful);
  HEAP_REALLOC_IN_PLACE_ONLY growth now fails instead of
  moving. realloc_ip counter.
- Zeroing under glock: heap zero + VirtualAlloc memset of
  whole reservation (incl reserve-only: stall + all pages
  resident) + decommit memset. FIX zero after unlock;
  reserve-only untouched, first commit zeroes its range,
  recommit preserves live contents (existing log kept).

## 5. Exceptions / unknown VA / imports / stubs
- Census: 403 imports (KERNEL32 188, USER32 47, WS2 39,
  Uplay 24, Bink 17, GFSDK 29 total, Steam 8, rest small);
  NO PhysX import DLL (guest-internal/absent). bootshims
  one-line stubs 155: ret0 78, ret1 42, other 35.
- GFSDK generic (SSAO/ShadowLib/Godrays render entries,
  per-frame) logged EVERY call unbuffered: render thread
  paid a stderr line per frame. FIX sample first20+every
  1000th + gfsdk_calls verdict counter; return unchanged
  (success semantics guest already tolerates; out-param
  zeroing NOT guessed from mangled signatures alone).
- Uplay/Steam offline stubs audited: success answers are
  the proven offline contract (owned, no events), SAVE
  write counted loudly round6, persistence still open.
  Unknown VA still aborts/parks loudly, never fake-exec.

## 6. Re-audit rounds1-10 + CI fix
- Round10 CI single error fixed (above). Own round11 risks:
  condvar lost-wakeup paths audited (all signal paths
  broadcast under glock; thread-exit notify after done);
  QoS BACKGROUND for <=-2 could starve a guest thread the
  game expects to progress (Win32 idle semantics say it
  should yield; prio counters + device judge); setvbuf
  256KB per read handle (few handles); coalesce merges VA
  reservations (protect/committed reset on reuse);
  VirtualAlloc zero-after-unlock narrow race vs concurrent
  commit-inside write at a requested address (guest would
  be racing its own reservation).
- Guarded: sound/menu/control/census/save/guest-Low/Bink,
  binds/present/clear/ring/ASTC/input/translator/archive.

## Tests
- kernel32_test 607/607 (guest-low0), 607/607 (unset),
  517/517 (persist0+guest-low0): new coalesce reuse,
  shrink-realloc in place, in-place-only fail, reserve->
  commit zero/recommit preserve, condvar timeout duration,
  WFMO any/all. Thread-exit wait covers notify path.
- audio_backend_test PASS; input_state_test PASS;
  metal_backend_test PASS (present model unchanged).
- Shim: kernel32.c 5 errors = HEAD baseline 5 (fseeko
  decl); threads.c/bootshims.c 0; AC4Perf.m 23 = HEAD 23.
  CI real SDK is proof.

## Changes (round11, code only, unproven on device)
1. Condvar guest waits + broadcasts + thread-exit notify;
   alertable poll removal; WFMO wait accounting.
2. Lock-free CS hash hit path; cs_hash re-init clear;
   CS enter/contended/wait counters.
3. Darwin QoS thread priorities (was no-op on iOS);
   thread/prio counters.
4. Heap coalescing; realloc in-place shrink + in-place-
   only fail; zero/memset out of glock; reserve untouched;
   frag stats.
5. setvbuf 256KB read handles; read histogram + forge/pck
   census; verdict runtime= append.
6. Audio clock adaptive sleep; GFSDK log sampling+counter.
7. Round10 VC block-capture CI fix.
NOT done: async overlapped queue/prefetch, CS spin,
processor-count change, GFSDK out-params, UPLAY save
persistence, Bink audio (all unproven/device data first).

## Open list (numbered)
1. CI round11 dispatch result; artifact NOT downloaded,
   no IPA before 03:25 UTC Dec22.
2. Device after 03:25 only: runtime= thr/prio/cs/cont/
   cs_wait/coal/realloc_ip/wake (wake << old polls),
   rdh histogram + forge_rd + pck share, gfsdk rate,
   frag, load_wait_ms vs round6 shape, QoS effect on
   frame thread vs workers, audio underrun_new unchanged.
3. Async IO/CS spin/CPU-count only if counters prove it.
4. Final: bump 0.90 -> 0.91, bundle msl_all incl
   shader_manifest.txt, build IPA after 03:25 UTC.
