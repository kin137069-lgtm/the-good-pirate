# phase399 - keep passes, speed them: layout state no-copy, local only
Hamza 2026-12-29: "When you get to 400 get me a new
ipa". NO IPA before phase400 completed. No pass
removed/merged/skipped. HEAD phase398 45203ab, no
parallel worker landed, dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched,
derived local, nothing deleted, nothing pushed.
Storage ~92.90GB/100GB.

Evidence (code): apply_render_state's vb-plan
compare (every draw) and fetch_oob_guard (every
encoded draw) each copied the layout ResPtr
(shared_ptr atomic inc/dec) only to read identity /
guard-cache fields; the layout19 used-mask read on
the vb-plan miss path copied it again. A matching
cached handle already names the exact Res (release/
phase361 replace clear the slot, phase396 contract)
and neither site mutates anything but the Res's own
lazy guard cache.

Fix: ac4_metal_layout_state_cached in the header.
Matching handle reads/fills the Res in place with
no copy (ensure_layout_guard_cache now takes the
raw Res*), mismatch exact prior find_res held in a
local store. Identical used-mask, fetch caps and
census. Counter laystate nocopy/miss census part2c
next to sc19. Phase229/356/360/361/363-366/368-398
+ menu/sound/control/all14194/wholegame/save/
640x360 guarded.

Host metal_backend_test PASS incl 5 phase399 asserts
(cc test+metal_backend.c+metal_format.c); census
part2c format/args 157/157; apple.mm shim syntax 94
errors = HEAD phase398 under clang++-23 -D__APPLE__
-Itools/metal-shim -fblocks -ferror-limit=0, zero in
new code. Encode CPU only, phone unproven; judge
laystate nocopy>>miss with err/disc same-or-better
on the phase400 test, else undo phase399 exactly.
No IPA built/packaged/uploaded/sent, nothing pushed.
