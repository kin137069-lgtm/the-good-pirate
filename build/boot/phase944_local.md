# Phase 944 local - pass size casts once, NO IPA

- Attachment sink: aw/ah cast to uint32_t for size bucket, pass snapshot and ds-atlas verdict per pass (~111 passes/worst CB); cast once (paw944/pah944) exact, identical bucket/snapshot/atlas verdicts, swap910/911 untouched, every pass kept. Counter census part2p4 46/46. Judge nocopy>0, census present not FORMAT-NIL, err/disc/tornskip same-or-better vs 1.24 on next explicitly-asked test; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-943 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census part2p4 46/46 (split before 91). Storage ~94.43GB/100GB. No IPA, nothing pushed, phone unproven. 1.25 test pending.
