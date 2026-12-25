# phase114 1.13/113 - Video_71 + 1.12 AC4LOG113, fix in one try
Video_71 frames first (180s): 0:05 building pipelines 82%;
0:20-0:50 control-center/delete-photo dialog over game (Hamza);
1:05 AC IV logo fps19.5 ram606; 1:20 Animus loading; 1:35 menu
cards start-new-game normal fps11 ram933; 1:50 start card fps8
ram1166; 2:05 Animus fps2.5 ram1327; 2:20-2:35 black saving;
2:50 black UBISOFT Presents; video ends before scene visible,
no staircase in sampled frames. Autostart/menu/sound/control
guarded; torn-blit NOT judged ineffective (scene not reached),
kept exact, not undone, not stacked.
AC4LOG113 (1.12): menu gpu avg15ms max19-22 frame p50 35-57ms
ram553-962; scene collapse presents2085 worst CB seq1789
gpu7105ms passes110 draws599 attach273mb binds10312, slow CBs
13x gpu1.8-7.1s passes104-129 draws237-896 indices2.1-3.5M
attach263-342mb binds7.7-13.1k; fps3.5-4.5 p50 135-205 p95
349-430 ram1310-1335/2048 sound/control OK swap1152x648
tornskip11 stale10 blits_new4-5/10s retry126 err2 code1
innocent-victim disc327 tout11 skip_pipe43 maps_pf3102
ring_full55931/ovf15708/back39431 encode_us_pf28586
lock_wait4412ms commit_wait735ms fault interval.
Log bugs proven: sync_new underflow 18446744073709550656,
shader built0 (marker-skip never set shaders_built),
first_err topkey0/faultdist0 on code1 (distinct/top only
computed for code3, faultops735).
Fix one try phase114:
1. Ring segments + overflow chunks hazard-untracked. Slices
   already manually lifetime-tracked (segment rotation +
   ring_inflight + completion watermark, overflow recycle
   after done+3 presents); Metal hazard tracking on top
   serializes CBs touching a segment. Exact prior slices/
   sizes/policy, only resource option changes.
2. AC4LOG113 correctness: delta clamp (no underflow),
   shaders_built noted on marker-skip (built14194),
   distinct/top/first_err_topkey for every error code
   (isolation/quarantine stay code3-only exact prior).
3. EncodeTimer113 sampled 1/32 draws scaled x32 (logging
   itself was 2 clock reads x ~874 calls/pf in encode_us).
4. Session v114=hazard_untracked_ring1/enc_sample32/built/
   firsterr_topkey.
Guard sound/menu/control/disclaimer/all-14194/autostart/OOB/
IB cache/census/pad trim/skip-hold/torn-blit. No dead route
revived (ring96/segment commits/top-key quarantine/proportional
skip/phase86 Low/pacing/2s wait/uncapped skip).
Host metal_backend_test PASS, package dry-run PASS.
Workspace 79.75GB/100GB before build.
CI 51805768397 queue-cancelled 0 steps (no runner); fresh
dispatch 51807711313 success exact head 872f2dd. IPA
110441497 md5 b25c00eb23dde3245473eab1c0435c67 entries14204
msl14194 game0 plist1.13/113 expanded signature14027/14027
increased-memory. Drive private replaced shared=false MD5
verified equal local.
