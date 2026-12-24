# phase112 1.11/111 - 1.10 logs only, NO video stated
Logs: guest entry after building, presents2636 (session
last 2618), menu fps44 ram420-650, sound/control OK,
built14194 census, swap1152x648, scene fps2.5-4.5
frame_p50~414ms p95~536, ram_max1445 under 2048 cap,
err12 all early (presents1502-1736, err_new0 in scene),
disc246 tout138 skip_pipe33, v110 holdin136/
framegpu5985/tinycb1331, v108 hold9/rel9, skiptrig136
skipfr145, maps_pf~3487, ring_full19824 ring_ovf18135,
scene passes_pf13-32 attach34-83MB/pf, gpu_ms_max8901.
Vs 1.09 disc309 tout180 err4 fps1.5-4 ram1384 hold~11:
v110 gate fired and disc/tout fell, scene FPS/blocks
not fixed. Skip-hold gate kept, not undone.
Proven cause in code+logs: holdin136 vs hold9. A
skipped frame still encoded clear-only passes + copies
into a 2-pass/0-draw CB (slow cb seq2353/2357/2361
gpu4069/2815/8901 queued behind big 110-127-pass
frames), timed out at 200ms commit bound, re-fired
hold entry and reset skip_held every time, so hold
never progressed; stale clears executed after the real
frame and wiped RTs (blocks). Fix ONE mechanism, inert
skip frame: clears pend during skip (clear_rtv/dsv/
flush/clear_uav; next real pass loadClears, present
flush no longer clears swapchain), 0-draw/0-dispatch
skip CB drops uncommitted (no sem wait/tout/queue
slot; its copies already timeout-discarded tout138),
hold re-entry counts as held frame, never resets.
v111=clearpend/skipcb/reentry/holdmax in session+census.
Guard sound/menu/control/disclaimer/all-14194 building/
autostart direct cutscene (manual cancel)/OOB/IB cache/
census/pad trim/skip-hold. Never revive ring96, segment
commits, top-key quarantine, proportional skip budget,
phase86 Low/pacing, 2s wait. Host metal_backend_test
PASS, package dry-run PASS (14194 msl, 14204 entries,
game0). Private test only, not proven working.
CI run 51516118788 success headSha fae666d verified.
IPA TheGoodPirateFull-1.11.ipa bytes110436639
md5 a0299329721540f32af34edce181fe4f entries14204
msl14194 game0 plist1.11/111 no $( placeholders,
signature VERIFY OK page hashes14026/14026,
increased-memory entitlements slot match. Drive same
private file replaced, shared=false, remote size/MD5
equal local. Private test 1.11 ready, not proven.
