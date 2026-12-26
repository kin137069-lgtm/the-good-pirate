# phase118 1.17/117 LOCAL ONLY - no IPA built/uploaded/sent
Hamza rule: no IPA until sure it works. This phase is code +
host tests only. Phone behaviour NOT proven, not claimed.

Proven inputs: guest queried seed save tuple
4/4/6/2/2/0/1 -> 9/9/6/7/7/0/1, blind autostart took
new-game route, seed overwritten by 7 writes.

A) Save
- AC4Game.mm seed force-restore versioned: marker
  Documents/save/.save118-seed-marker = v118 + hash/size of
  save_story/{1,2}.save. Current Documents/save/{1,2}.save
  backed up to backup118-<timestamp>/ before overwrite.
  Overwrite on marker mismatch AND every launch until
  Documents/save/.save118-continue-proven exists (never
  auto-set; create only after phone Continue proof, before
  real progress matters, else next launch restores seed
  again with backup). Identical dst: no backup/no write.
  Log save118 seed/cur/now hash+sizes each launch.
- AC4Input.m autostart: AC4_STORY_SEED set by shell when
  seed present -> pulse cap 6 title-only, stops at Animus
  menu for manual Continue. No seed = prior 14. Manual
  cancel unchanged.
- Save evidence survives trim: bootshims last
  GetSavegames count + last Open slot/mode/ok + last Read
  want/off/got exposed via Ac4BinkStats; AC4SESSION line
  v118save tuple open/close/read/write/setname/remove/getsg
  + lastgetsg + lastopen + lastread every verdict.

B) Wholegame residency
- Cache geometry mirrors guest: wg_mips =
  min(e.mips, maxmips(halved)) - drop, upload only wg_mips
  levels (tail walked for blob validation). Guest phase85
  geometry untouched.
- Graded pressure: warn evict oldest 50% bytes, critical
  evict to 128MB floor, no whole clear unless still over
  floor. Pipeline pressure policy/resume unchanged.
- wg bytes count in budget gates (ASTC mip-want, non-ASTC
  downgrade, exceeded log); resident wg entry not double
  counted as add (adoption transfer net zero).
- Counters wg_miss_mips/fmt/dims/noentry (first mismatch),
  wg_adopt_bytes, wg_pressure_evicted, in session v118wg.
- Per-launch resident reload separate from validation
  marker: marker-skip launch reloads first sidecar entries
  budget-capped, own progress stage "Loading whole game
  textures", index/marker untouched, wg_resident_reloaded.

C) Traffic
- Bind-plan split: CB out of hash, bind_cb always runs
  (bc-cache desired state), plan skips SRV/sampler only
  (+ class placeholder/lens whose inputs are hashed;
  placeholder split not isolated, kept in plan). UAV/VB
  loops unchanged. No pass reordering, no bigger ring, no
  segment commits. Counters bind_plan_skip/miss/cb_binds.
- Map coalescing: counters only (map_coalesce_opp/bytes,
  encode epoch + commit guard). Reuse not implemented:
  reader set (copy/clear/UAV/deferred replay/committed CB)
  not provably closed host-side.

Guards unchanged: sound/menu/control/disclaimer/all14194/
autostart cancel/OOB/IB/skip-hold/torn/hazard/pressure
pipeline policy/resume. Version 1.17/117 for log identity.

Host: metal_backend_test PASS (phase118 geometry/pressure/
miss/budget/coalesce asserts), bootshims syntax PASS,
package dry-run PASS msl14194 entries14206 game0,
self-test PASS. No IPA. Workspace 86.3GB/100GB at start.

Sure-works criteria checklist (ALL required before any IPA
is called working; phone proof, pics/logs govern):
[ ] Launch log save118 seed_present=1 restore=1, restored
    hash/size == seed hash/size for 1.save and 2.save,
    backup118 dir created iff cur differed.
[ ] Autostart118 story_seed=1 pulse_cap=6, pulses stop,
    Animus menu reached, no new-game start, manual input
    cancels autostart instantly.
[ ] Manual Continue loads story scene (not new game, not
    cutscene start); session v118save lastgetsg>=1,
    lastopen mode0 ok1, lastread got>0.
[ ] Second launch: seed restored again (guest writes did
    not permanently replace it); after Continue proof,
    .save118-continue-proven created and later launch
    restore=0 with progress kept.
[ ] Wholegame: first launch validation built bad=0;
    second launch resident reload rc=1 cache>0 wgmb>0,
    adoption wg_adopted>0 adoptmb>0, miss reasons explain
    non-adoptions (no unexplained miss_mips spike).
[ ] Pressure event: wg cache shrinks graded (warn ~50%,
    critical to ~128MB), not whole-cleared, no crash.
[ ] Traffic: bind_plan_skip rises vs miss, bp_cbbinds>0,
    CB contents correct on screen (no stale constants),
    mapcoal_opp reported for coalesce decision.
[ ] Guarded systems: sound audible, menu/control work,
    disclaimer passes, shaders built 14194, 640x360,
    no black/torn frames, FPS/RAM not regressed vs 1.16.
[ ] Hamza confirms on phone + logs; only then IPA/release
    discussion. Until then private labelled test only.
