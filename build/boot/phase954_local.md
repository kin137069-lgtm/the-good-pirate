# Phase 954 local - stencil dc bytes twice once, NO IPA

- Attachment sink: stencil DontCare sb*2 byte product evaluated in attach_bytes min per stencil-dc pass after sb computed; computed once (sb954) exact, identical stencil_dc/attach byte counters and DontCare verdicts, phase229/356 and swap910/911 untouched, every pass kept. Counter stencildcbytes954 census part2p4 66/66. Judge nocopy>0, part2p4 present not FORMAT-NIL, err/disc/tornskip same-or-better vs 1.24/1.25 on next explicitly-asked test; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-953 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census part2p4 66/66 (split before 91). Storage ~94.41GB/100GB. No IPA, nothing pushed, phone unproven. 1.25 test pending.
