# phase451 - HARDER map-family raw batch, local only
Hamza harder/full; 1.22/122 sent, NO IPA here.
Tasked 446; parallel 446-450 landed mid-work,
waited, renumbered 451, none swept. No pass
removed/merged/skipped. Storage ~93.55GB/100GB
(93,547,316,555 checked at start), nothing
deleted, dirty build_fast + untracked untouched,
derived local, no push.
Evidence: Map/Unmap/UnmapData/Readback x10 sites
buf_of(&owner)/tex_of(&owner) copied owner ResPtr
per call (host Map/Unmap x883k) only to read/
mutate fields in-call under g_mu; readback also
re-walked guest_buf_len. No called path releases/
replaces handle mid-call (grep-checked).
Fix: map_buf_raw/map_tex_raw single raw walks
mirror buf_of/tex_of exactly (leaf owner even buf
nil, ASTC view stop + resource owner, broken
chain nil+null, callers short-circuit), res_raw
owner census replayed per level, readback guest
from same leaf. Counter maprawnc part2e 22->24.
Phase229/368-450 guarded, zero undos stay undone.
Host PASS incl 3 asserts; census 2e24 fmt/args
exact; shim 94 errors = HEAD zero new. Phone
unproven; judge maprawnc nocopy>>miss err/disc
same-or-better on later Hamza-asked test else
undo 451 exactly. No IPA built/sent, no push.
