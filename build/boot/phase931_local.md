# Phase 931 local - depth clear flags once, NO IPA

- Attachment sink: pending depth-clear flags cl448->second[2] read three times per depth pass (stencil-clear, depth-clear, cflags); read once (cflags931, 0 when no pending clear) and reused exact, identical clear actions/verdicts, phase229/356 guarded, swap910/911 untouched, every pass kept. Counter clrflags931 census part2p3 67/67. Judge nocopy>0, part2p3 present not FORMAT-NIL, err/disc/tornskip same-or-better vs 1.24 on next explicitly-asked test; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-930 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census part2p3 67/67 (split before 91). Storage ~93.87GB/100GB. No IPA, nothing pushed, phone unproven.
