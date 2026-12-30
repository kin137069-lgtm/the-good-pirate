# Phase 964 local - pass snapshot arrays once, NO IPA

- Attachment sink: pass snapshot loop re-indexed eff.rtv/eff.tex and g561.pass_rtv/pass_tex arrays per slot/pass; array bases read once (ertv964/etex964/prtv964/ptex964) exact, identical snapshot/pass identity, swap910/911 untouched, every pass kept. Counter passsnap964 census part2p4 86/86. Judge nocopy>0, part2p4 present not FORMAT-NIL, err/disc/tornskip same-or-better vs 1.24/1.25 on next explicitly-asked test; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-963 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census part2p4 86/86 (split before 91). Storage ~94.45GB/100GB. No IPA, nothing pushed, phone unproven. 1.25 test pending.
