# Phase 927 local - stencil format verdict once, NO IPA

- Attachment sink: is_stencil_fmt(fmt450) recomputed at stencil-clear site per depth pass although phs539 already holds the exact verdict for the same fmt450; reuse phs539 exact, identical stencil load/clear actions, phase229 guarded, swap910/911 untouched, every pass kept. Counter stencilfmt927 census part2p3 59/59. Judge nocopy>0, part2p3 present not FORMAT-NIL, err/disc/tornskip same-or-better vs 1.24 on next explicitly-asked test; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-926 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census part2p3 59/59 (split before 91). Storage ~93.87GB/100GB. No IPA, nothing pushed, phone unproven.
