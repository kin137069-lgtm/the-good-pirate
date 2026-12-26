# phase119 local verify of phase118 (bd61776) - NO IPA
Inputs: 1.16 logs 2026-12-26 18:09-18:15 (presents3684,
err10 GPU page fault, wgcache0/wgmb0/wgadopt112/wgevict4955
at end, wholegame116 built10279 bad0 resident639MB
cache5324, save tuple 4/4/6/2/2/0/1 -> 9/9/6/7/7/0/1
writes 18:13:40-50, after 14-pulse window ended ~18:12:35).

Verified OK, unchanged: seed restore order (start() before
bootThread/guest-entry noteGuestEntry, env set before cap
read), cap6 = guest+18..33s title-only, manual cancel
unchanged; wg geometry formula = guest phase85 (halved
maxmips clamp, drop, e_mips0), upload levels drop..drop+
mips-1; graded pressure target/loop (warn 50%, critical
128MB floor, sole-entry warn retained by design); resident
reload separate marker/index, budget cap loop-top + LRU
evict to cap; bind-plan CB always, SRV/sampler skip only.

Provable bugs fixed:
1. Budget add (adoption killer): phase118 add =
   full_chain - wg_have. >512 tex1 wg_have = kept ~1/4
   chain, add ~3/4 chain, resident(tex+wg)+add crossed
   budget, gate added 2nd drop, geometry then never
   matched wg entry. Fix: kept_base at base drop, wg_have
   subtracted only when wg entry matches predicted
   base-drop geometry/fmt/type (will really adopt); miss
   case add = kept_base. Helper ac4_metal_wg_budget_add.
2. Adoption type: wg creates Cube for slices6 square,
   guest Cube only misc-cube array6; adoption checked
   dims/slices/fmt/mips not type, square 6-slice non-cube
   guest array adopted a Cube. Fix: type compare in
   dims_ok (miss_dims), helper ac4_metal_wg_tex_type,
   also used in budget will_adopt prediction.
3. Seed marker/backup: marker written even if restore
   copy failed (with continue-proven set, never retried);
   backup copy failure ignored then dst removed (only
   current save lost). Fix: backup failure aborts that
   file, marker written only when both dst verified ==
   seed, log save119 restore_verified.

Guards untouched: sound/menu/control/disclaimer/14194/
autostart cancel/skip-hold/torn/hazard/OOB/IB/pressure
pipeline policy. No version bump (log identity stays
1.17/117 phase118), no package/upload/IPA.
Host: metal_backend_test PASS incl phase119 asserts
(warnings pre-existing). Apple .mm not host-compilable;
changes are arithmetic/branch only, no new API.
Phone behaviour NOT proven, not claimed.
