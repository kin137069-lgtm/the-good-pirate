# phase115 1.14/114 - Hamza all-in-one order 2026-12-25
Order: whole game textures/metal/shaders/what makes 4fps build
first launch real time menu->last cutscene->side missions;
resolution low fucked like early BO2; fix all glitches from
logs/videos; web story save merged in IPA start from playing;
no IPA unless all 100% implemented+host-verified.
1. Whole-game first-launch build: existing all-14194 shaders
(VS8537 PS5591 CS66 + CS pipelines) + recorded/seeded render
pipelines (seed grown 779->835 from all device bake logs),
then NEW ac4_metal_build_whole_game before guest: EVERY ASTC
texture entry (10279, 3.008GB) geometry-validated + paged
with progress, resumable index, marker only bad=0; depth/
sampler state grid + pass template. Host prewarm vs real
sidecar: done=10279/10279 bytes=3008477872 bad=0 (43s host).
Honest limit: forge census gives shaders, not VS/PS pairing/
layout/blend, so render pipelines = recorded+seeded exact/
generic warm, not invented cartesian combos.
2. Low res: Low scale33 = exact 640x360 guest display/swap
(was 1152x648), tex1/fx0/MSAA/pacing frozen proven (no
phase86 combo). Attachment area 0.309x: ~300MB/pf -> ~93.
3. Glitches: core traffic cut by res; torn-blit/skip-hold/
hazard ring/OOB/IB cache/pad trim guarded unchanged.
4. Story save: web 100% sync PC save (fixgamerhub/mediafire,
1.save 3494B profile + 2.save 79321B story, Uplay header
0x228 name AC4BF[0]-tm_2025_11_28) merged in IPA save_story/,
shell copies to Documents/save if absent never overwrite.
UPLAY_SAVE_* API implemented from exe call sites (Open slot/
mode/out/overlapped, Read, Write, SetName, Close, Remove,
GetSavegames list{count,items{slot,name}}); guest XORs
payload, file=header+payload, Read serves payload only.
Loadability on phone unproven until Hamza test/logs.
Host: metal_backend_test PASS, runtime syntax OK, package
self-test+dry-run PASS entries14206 msl14194 save2 game0.
Workspace 82.18GB/100GB. Private test only.
CI 51841721756 success head 3c5760f. IPA 110521489 entries14206
msl14194 save2 game0 plist1.14/114 expanded signature14027/14027
increased-memory md5 6888e2b31ef7d943d7bf912df573b424.
Drive private replaced shared=false MD5 verified equal local.
