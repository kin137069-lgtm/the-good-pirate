# phase121 local - Video_83 + 1.17 logs - NO IPA
Hamza 1.17: "Still fucked but now we got the fucked
resulotion but even though the game still 2fps shit."
Local fix only, no IPA built/packaged/uploaded/sent
until sure it works.

Frames first (Video_83.mp4, 68.4s, Drive
1aLnTzxj950rGJOdzc7CCu6gDtDRfjN7i): 0s Animus particles
+ subtitle; 5-30s grey/black loading, light streak;
35s ship scene torn diagonal noise + grey silhouettes;
40s grey; 45s ship deck, torn top; 50s grey; 55s ship
man, purple torn stripe; 60s grey; 65s ship mast
cleaner; 67s control centre. Low res applied and
visible; scene torn/grey, not clean.

Logs (stage E20FB9B4, session FBBFCEC5, ac4 0D99351A,
stderr CCE5F5A1, bake 0E79EE55, crash E766C666,
marker 41A5A341): ver=1.17/117 swap=640x360
built=14194 sound=OK control=OK dispatch=0.
Intro/menu presents334-3371 fps45.5->11.5, gpu avg5ms
max18ms, err0. Scene from ~3383: slow CB seq3346
pres3392 gpu3571ms passes111 draws602 indices2451249
attach104mb binds9411; AC4LOG113 scene pf passes41-87
draws59-131 indexed164-601 indices0.8-2.4M binds
3685-8861 maps1439-3242 attach43-88mb, cpu encode
8.4-18.9ms/pf, gpu avg727-1697ms, frame p50
137-211ms p95 371-437ms, fps0.9-5.0. First err
pres3418 code3 GPU page fault, err48 total, disc81
tout41, queue recreated gen38, fault top key
028ab900/24cb6659 (terrain VS/PS, cb0 only + t0-t3)
73-143x per faulting CB, also 92f7feda/1f6cf1b0
(ocean) 64x. Resolution alone ineffective for scene
fps: KEEP 640x360 (Hamza ordered low res, intro
smooth at it, no evidence raising it helps; fault is
resolution-independent). Proven cause of seconds-long
frames is page-fault + queue recovery + timeout
discards, not encode/bind/attach traffic (encode
<=19ms/pf, attach <=88MB/pf).

Undo ineffective exactly: phase120 compute bind cache
reverted in full (dispatch=0 in 1.16 and 1.17, cannot
affect scene; extra state risk). Bind-plan 118/119
kept (bp_skip57629 of 250368, real skips, no fault
link proven). Guarded list untouched.

Fix: vertex-fetch guard placeholder hole. A layout-used
slot with no VB / failed alloc binds the 16MB zero
placeholder but capacity was AC4_VB_UNGUARDED, so an
index span past 16MB/stride fetches off the allocation
= page-fault class. Now capacity =
ac4_metal_placeholder_vb_capacity(stride,need); only
draws that would fetch past the placeholder skip,
in-bounds missing-VB draws exact prior. Honest:
vbmiss0 in 1.17, so this closes the class, it is NOT
claimed as the proven 1.17 fault slot. Fault log now
also prints top_n_sum/top_n_max/top_vbmin for the top
fault key (logging only, cheap, per-op ints) so the
next fault names draw size + smallest bound VB.

Host: metal_backend_test PASS incl phase121 asserts
(cc test+backend+format+astc_sidecar). Apple .mm not
host-compilable here; edits mirror existing shapes.
Phone FPS/blocks NOT proven, faulting resource still
unisolated, no claim, no IPA.
