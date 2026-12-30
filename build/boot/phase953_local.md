# Phase 953 local - stencil clear flag once, NO IPA

- Attachment sink: cflags931 & 2 stencil-clear flag evaluated for st_clear and again in pending-clear branch per depth pass; computed once (stencilflag953) exact, identical clear/DontCare actions, phase229/356 and swap910/911 untouched, every pass kept. Counter stencilflag953 census part2p4 64/64. Judge nocopy>0, part2p4 present not FORMAT-NIL, err/disc/tornskip same-or-better vs 1.24/1.25 on next explicitly-asked test; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-952 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census part2p4 64/64 (split before 91). Storage ~94.41GB/100GB. No IPA, nothing pushed, phone unproven. 1.25 test pending.
