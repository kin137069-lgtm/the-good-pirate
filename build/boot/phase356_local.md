# phase356 - keep the passes, speed them up: depth-unused DontCare - NO IPA
Hamza 2026-12-28 17:57: "Keep the pases and speed them
up" + 15min reminder check doing vs idle (parent updated
reminder, next ~18:01). No pass removed/merged/skipped.

Evidence (1.19 pics/logs, phase355): improvement kept,
phase229 guarded (dc unlearn1023->0, storedc997->4,
stencil1063->0, menu16->33fps, good pres2463 then flat
grey pres2464, blocks remain scene2-5.5fps, err10-13,
disc37 tornskip25 tout28, worst CB 113 passes/1084
draws/141mb attach/13018 binds gpu7761ms, fault topkey
028ab90024cb6659 94/104). Census: passes42644,
cds7807 color+DS, cnods32681, ds_only2156, post_quad
32925, depthoff47632 draws; dc load saved 26428 passes/
6218MB, storedc 5484/1201MB waste7565/4702MB,
stencildc 3611/793MB. Depth load was unconditional
Load in every DS pass (clear aside) and depth store
only via store-DC learning, while stencil-unused sig
learning already proved the mechanism on a 1-byte
plane; depth plane is 4 bytes.

Fix: depth-unused sig DontCare, exact mirror of
stencil-unused. A draw consumes depth iff enable &&
(write || func2..7) (ac4_metal_depth_used; unknown/
missing state = used, exact prior). Pass sig (phase229
first-draw identity) with 2 consecutive drawn passes
never consuming depth learns; next identical pass
depth load+store DontCare, pending depth clear vetoes,
MSAA excluded, contradiction unlearns + blacklists
permanently (phase229 contract), empty passes never
teach. Every pass/draw kept; only depth attachment
traffic cut. Counters depthdc passes/MB/learn/unlearn
in census part2c v100 line. Normal/depth-used path
exact prior; phase229 + 1.18 gains + menu/sound/
control/all14194/wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 8 phase356 asserts.
Storage 91,698,570,457 B (~91.70GB/100GB) checked
first, nothing deleted, dirty tools untouched, no IPA
built/packaged/uploaded/sent, nothing pushed, derived
local only. Phone FPS/blocks unproven until Hamza
explicitly asks a named private test; if depthdc
learns but blocks/FPS unchanged or worse, undo
phase356 exactly. Next sink if this lands: faulting
draw/resource topkey028ab90024cb6659 + alternate-
present contents loss, isolate before fixing.
