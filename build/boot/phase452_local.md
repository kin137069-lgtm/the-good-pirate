# phase452 - HARDER fx attachment locals, local only
Hamza harder/full; 1.22/122 sent, NO IPA here.
No pass removed/merged/skipped. Storage ~93.79GB
/100GB (93,791,464,690 checked at start), nothing
deleted, dirty build_fast + untracked untouched,
derived local, no push.
Evidence: apply_render_state fixed-state block read
attachment width/height (ObjC property calls) up
to 7x per draw: fx_att_same compare, fx_same
compare, plan fill, viewport fallback, scissor-off
sv+rect, scissor-on clip+partial -- all on
eff_first_tex(eff_in), att0/rt0 the same call.
Fix: size read once into fx_att_w/h452 locals at
block entry, identical values/verdicts/rects, nil
tex exact prior 0s behind same nil guards.
Counter fxattnc census part2e 24->26.
Phase229/368-451 guarded, zero undos stay undone.
Host PASS incl 3 asserts; census 2e26 fmt/args
exact; shim 94 errors = HEAD zero new. Phone
unproven; judge fxattnc nocopy>>miss err/disc
same-or-better on later Hamza-asked test else
undo 452 exactly. No IPA built/sent, no push.
