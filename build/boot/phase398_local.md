# phase398 - keep passes, speed them: scissor-empty verdict cache, local only
Hamza 2026-12-29: "When you get to 400 get me a new
ipa". NO IPA before phase400 completed. No pass
removed/merged/skipped. HEAD phase397 5daa368, no
parallel worker landed, dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched,
derived local, nothing deleted, nothing pushed.
Storage ~92.90GB/100GB at task start.

Evidence (code): impl_draw copied the raster ResPtr
(shared_ptr atomic inc/dec) on every draw for the
round19 scissor-empty check and, with scissor on,
re-read the eff tex ObjC width/height + clip math,
although the skip verdict is fully named by ctx uid,
raster handle + cached-slot identity, nsc, sc[0]
rect, eff first-tex identity and res_gen (release/
replace bump it; raster.scissor is create-only).
Phases390-397 cached the clear/quarantine/vbmin/
scene/eff-clear per-draw work; this verdict was not
cached.

Fix: ac4_metal_sc19_plan_hit in the header. Cached
verdict keyed by those inputs: repeat skips the
copy/reads and returns the identical verdict (skip
still counts sc_empty_skip), any change re-runs the
exact prior check. Fill only when the raster slot
is current (raster_res_h==raster, incl. h==0), so a
later create under an unresolved handle is never
masked (phase390 completeness class); eff tex
identity in the key catches a later-appearing
target. Counter sc19 skip/miss census part2c next
to effclr. Phase229/356/360/361/363-366/368-397 +
menu/sound/control/all14194/wholegame/save/640x360
guarded.

Host metal_backend_test PASS incl 5 phase398 asserts
(cc test+metal_backend.c+metal_format.c); census
part2c format/args 155/155; apple.mm shim syntax 94
errors = HEAD phase397 under clang++-23 -D__APPLE__
-Itools/metal-shim -fblocks -ferror-limit=0, zero in
new code. Encode CPU only, phone unproven; judge
sc19 skip>>miss with err/disc same-or-better on the
phase400 test, else undo phase398 exactly. No IPA
built/packaged/uploaded/sent, nothing pushed.
