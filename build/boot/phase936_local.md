# Phase 936 local - depth pending-clear verdict once, NO IPA

- Attachment sink: cl448!=cld539.end() evaluated for clear flags, its census, stencil-clear, depth-clear and the clear branch per depth pass (~111 passes/worst CB); computed once (hasclr936, before the erase inside the branch) and reused exact, identical clear/DontCare actions, phase229/356 guarded, swap910/911 untouched, every pass kept. Counter hasclr936 census part2p3 77/77. Judge nocopy>0, part2p3 present not FORMAT-NIL, err/disc/tornskip same-or-better vs 1.24 on next explicitly-asked test; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-935 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census part2p3 77/77 (split before 91). Storage ~94.07GB/100GB. No IPA, nothing pushed, phone unproven.
