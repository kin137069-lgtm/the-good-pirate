# Phase 922 local - depth store-dc known load action, NO IPA

- Attachment sink: depth store_dc_attach arg read da456.loadAction ObjC property per depth pass (~111 passes/worst CB) although the exact Load/Clear/DontCare branch just set it; tracked depth_load922 exact in both Load branches, identical store-DontCare verdicts/order, phase229/356 depth DontCare guarded, swap910/911 untouched, every pass kept. Counter depthla922 census part2p3 49/49. Judge nocopy>0, part2p3 present not FORMAT-NIL, err/disc/tornskip same-or-better vs 1.24 on next explicitly-asked test; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-921 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census part2p3 49/49 (split before 91). Storage ~93.87GB/100GB. No IPA, nothing pushed, phone unproven.
