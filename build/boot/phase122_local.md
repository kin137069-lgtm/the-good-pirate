# phase122 local - guard mirrors descriptor - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 88.73GB/100GB at start.

Evidence carried from phase121: 1.17 scene fps0.9-5.0,
gpu avg727-1697ms, err48 code3 GPU page fault, fault
top terrain 028ab900/24cb6659 73-143x/CB, encode
<=19ms/pf. Faulting resource still unisolated; no
claim this phase names it.

Proven code mismatch (audit, not guess): vertex
descriptor (render_desc) clamps layout elem slot to
15 (buffer 30-15) and resolves append offsets via
ac4_metal_resolve_append, but fetch_oob_guard skipped
slot>=16 elems entirely and treated append offset as
0, and used19 placeholder binding ignored slot>=16.
So need/stride were undercounted vs the actual fetch
geometry: a clamped/append attribute could fetch past
the bound VB15 allocation while the guard passed, and
a missing VB15 left a stale buffer bound at buffer15
for the clamped attribute. Page-fault class, same as
phase121 placeholder hole. Occurrence of slot>=16 or
unresolved append in the 1.17 run is unproven (layout
creates resolve append; layout_slot_ge16 value not in
local notes), so this closes the class only.

Fix: ac4_metal_guard_slot (clamp 15) +
ac4_metal_guard_elem_end (append resolves) in header;
guard accumulates need/step at clamped slot with
append_next[32] tracking mirroring resolve_append
(raw slot clamp31, DXGI bytes, elem order); used19
includes clamped slot. In-bounds draws exact prior;
guarded systems untouched; nothing undone (phase121
kept, phase120 stays undone).

Host numbers: metal_backend_test PASS incl phase122
asserts (cc test+backend+format+astc_sidecar, warnings
pre-existing). Model: 1600B VB stride16, clamped/
append elem need64: old cap100 (hi50 passed, fetch
past allocation), new stride64 cap25 (hi50 OOB skip,
hi25 in bounds). Apple .mm shim syntax check: no
errors in edited ranges; pre-existing shim errors
elsewhere (dispatch/GPUTime), .mm not host-compilable
here, edits mirror existing shapes, no new API.
Phone FPS/frames NOT proven, faulting resource still
unisolated, no claim, no IPA.
