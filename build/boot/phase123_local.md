# phase123 local - mixed-class slot guard - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 88.74GB/100GB at start.

Evidence carried: 1.17 scene fps0.9-5.0, err48 code3
GPU page fault, fault top terrain 028ab900/24cb6659
73-143x/CB, encode <=19ms/pf. Faulting resource
still unisolated; no claim this phase names it.
Isolation audit: terrain VS MSL declares cb0 only
(no structured/lens), PS no ac4_buf_lens, so the
lens-at-buffer15 vs VB15 (buffer 30-15) collision
found in audit is NOT the terrain fault; 4 VS in the
local MSL set declare lens, occurrence with a
slot15/clamped layout unproven, fix would move the
lens index across dxbc2msl+runtime+baked MSL =
guarded shader system, NOT done here, recorded as
next candidate only.

Proven code mismatch (audit, not guess): vertex
descriptor stepFunction is per-SLOT (render_desc: any
per-instance elem makes the whole slot per-instance,
stepRate last instance elem wins), but fetch_oob_guard
capped the instance span by need_i only and used the
MAX step rate (smallest span). A mixed-class slot
whose per-vertex elem ends past need_i fetches that
elem per instance past the bound VB while the guard
passed. Page-fault class, same as phase121/122 holes.
Mixed occurrence in 1.17 unproven; closes class only.

Fix: instance span caps by max(need_v, need_i) when
need_i present; ac4_metal_guard_step = min rate
(largest span, 0 rate = 1). Consistent layouts exact
prior (pure per-instance need_v=0; pure per-vertex
no instance fetch; one rate = min). Guarded systems
untouched; phase121+122 kept, phase120 stays undone,
top-key quarantine stays undone (phase107 verdict).

Host numbers: metal_backend_test PASS incl phase123
asserts (cc test+backend+format+astc_sidecar).
Model: 1600B VB stride16 mixed slot need_i16/
need_v64: old instance cap100 (hi50 passed, fetch
past allocation), new stride64 cap25 (hi50 OOB skip,
hi25 in bounds); guard_step(4,2)=2, (0,0)=1.
Phone FPS/frames NOT proven, faulting resource still
unisolated, no claim, no IPA.
