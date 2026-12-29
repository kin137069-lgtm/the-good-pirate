# phase447 - HARDER batch: tex/buf/owner 1-walk, local
Hamza harder/full; 1.22/122 already sent, NO IPA
here. No pass removed/merged/skipped. Storage
~93.55GB/100GB, nothing deleted, dirty build_fast +
untracked join/phase101 untouched, no push.
Evidence: ~15 sites re-walked RK_VIEW chain 2-4x
(tex_of+buf_of+buf_view_offset fallbacks SRV/CS/OM,
buf_of+view_len_clamped fill_buf_lens x3 + bufinfo,
clearUAV buf+offset+num/stride+guest, buf_of(&owner)
VB x2 + IB, tex_of(&owner) resolve x2, dispatch log
tex/buf x2) with hash finds + owner ResPtr copies.
Fix: single raw walks buf_owner_raw/tex_owner_raw/
tex_buf_raw447/buf_len_raw447 mirroring tex_of/
buf_of/buf_view_offset/view_len_clamped exactly
(ASTC view stop, leaf owner even buf nil, stride
resource Res, guest leaf, oob 0+log, clamp census),
res_raw census replayed per prior level, null exact.
Counter tbrawnc part2e 14->16. Phase229/368-446
guarded, zero undos stay undone.
Host PASS incl 3 asserts; census 2c91/2d150/2e16;
shim 94 errors = HEAD zero new. Phone unproven;
judge tbrawnc nocopy>>miss err/disc same-or-better
on later Hamza-asked test else undo 447 exactly.
