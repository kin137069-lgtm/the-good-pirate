# Phase93 — six-hour fix round 25 (final integration, NO IPA)
Started 2026-12-22 ~01:42 UTC. No IPA before 03:25 UTC Dec 22;
dry-run only, no CI artifact/Drive download, device unproven.
Storage 98.18GB/100GB (98180146055 B after tests, /tmp cleaned).
Base round24 cc5de10. Guarded paths untouched: sound/menu/
control/all-shader build, present bound2 + drawable pool3,
clears, guest-Low values, archive identity, ring, fx>=1
dispatch, verdict format. Derived data never public (script is
generic paths/counts only; MSL/keys/seed/bink_pre/liblifted
stay local). Untracked tools/Join-TheGoodPirate.exe +
join_parts.c left alone.

## CI backlog (one batched gh run list, no artifact download)
Latest success 50945209145 = round23b b9827b1 (cumulative:
proves real-SDK compile of everything through round23).
Round24 cc5de10 run 50946587898 QUEUED at check — round24
real-SDK compile NOT yet proven. Earlier failures are all
superseded by later cumulative successes (round23 0d94669
failure -> 23b memchr fix success; round20/19/18/14 failures
-> later rounds success). No backlog action except waiting
for the round24 (and this round25) run; do not stack
dispatches blindly — final packaging must use objects from a
successful run at the final commit.

## Full host test suite (all PASS, /tmp binaries, cleaned)
kernel32_test 1065 checks ini=1 / 975 ini=0; net24_test 433;
cpu23_test 2077; thread_seh_test 30; audio_backend_test PASS
(+env-gate +round15); input_state_test PASS;
metal_backend_test PASS; astc_sidecar_test PASS;
dxbc2msl_test.py PASS; lift23_test.py 54; pix45_raster
--self-test PASS; test_package_ipa.sh 25 passed;
phase93_package.py --dry-run PASS (below). SUITE_FAIL=0.

## Verdict length (measured, format unchanged)
AC4VERDICT literal 8354 chars, 753 format specs, 753 args
(parity proven by parse). Rendered ~6.2KB (all-short values)
to ~8.5KB typical, ~12.9KB all-10-digit, every ~10s, plus
AC4PERF ~0.5KB/2s and AC4SESSION ~0.35KB/10s: ac4.log growth
~1.13KB/s before other logs. Runtime cap 240KB trigger /
160KB tail keep therefore retains only ~145s of ac4.log and
trims (160KB rewrite + fsync) about every ~72s; verdict is
also mirrored via NSLog into ac4-stderr.log (same caps).
Mitigation already in place: ac4-session.log keeps a 32KB
tail of compact session lines (~90 verdicts, ~15 min) and
every verdict carries ver= identity, so a tail grab still
judges the last minutes + session maxima. No format change
this round: dropping census fields would break the
round1-24 verdict contract Hamza's logs are judged by, and
raising keep toward the 240KB trigger would trim far more
often (more IO on the perf tick). Known cost, accepted for
0.91; revisit only if device logs show the tail too short.

## Packaging script update (0.91, entries14204, manifest)
NEW tools/phase93_package.py replaces stale phase92_build.sh
(hardcoded 0.90 CI run 50890262255, ci_dl92, Full92, assert
0.90, output 0.90 IPA, omitted shader_manifest.txt = 14203
entries). New script: --dry-run validates all local inputs
with no download/link/zip/IPA; real mode requires
--ci-run <successful id>, refuses before 2026-12-22T03:25Z
(proven: exit 1 at 01:44 UTC), refuses unless plist 0.91/91,
links CI objects minus AC4BootFnsStub + liblifted + tbd,
strip, adhoc_sign + --verify (increased-memory-limit),
expanded plist (no $(), bundle id/executable), zip assert
exactly 14204 entries / msl14194 / game0 / manifest present,
output TheGoodPirateFull-0.91.ipa, sha256 printed.
Dry-run PASS 2026-12-22: msl=14194 bytes=170803893
manifest_sha256=3a5ca4ad5a7f889c34d682ecf3f742d00d9912a61e1
ba83711c1b8caeddbfa9a (full rehash, translate_all_msl
construction), entries=14204 (exe1 plist1 keys1 seed1
bink4 msl14194 census1 manifest1), seed 779000 B, keys
6048 B, census/entitlements/tools/liblifted/tbd present.
PENDING (expected): plist still 0.90/90 — version bump
src/ios/Info.plist 0.90->0.91, 90->91 is final-step only.
Only IPA on disk remains the old 0.90; NO IPA built.

## Final sequence (after 03:25 UTC only)
1. Confirm CI success at final commit (round24+25 code);
   use THAT run id for objects, never an older run.
2. Bump Info.plist 0.90->0.91 / 90->91, commit, push,
   dispatch CI, wait success (objects must carry 0.91).
3. tools/phase93_package.py --ci-run <that id>; verify
   entries14204/msl14194/game0/plist/signature/sha256.
4. Drive replace same file, remote size/MD5 = local, link
   anyone-with-link only on Hamza order; clean own
   intermediates, keep prior stripped rollback.
5. Numbered test matrix to Hamza (round12 section 5).

## Open list (numbered)
1. CI round24 50946587898 + round25 dispatch results.
2. Device judges all round1-24 census fields (unproven
   until Hamza runs 0.91); verdict tail ~145s accepted.
3. Final after 03:25 UTC only: sequence above, IPA, Drive.
