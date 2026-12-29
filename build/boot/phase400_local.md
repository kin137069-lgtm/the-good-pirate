# phase400 - keep passes, speed them: placeholder 14/15 plan - test IPA at 400
Hamza 2026-12-29: "When you get to 400 get me a new
ipa". No pass removed/merged/skipped. HEAD phase399
41de3f0, no parallel worker landed, dirty
tools/build_fast.sh + untracked join
tools/phase101_budget.py untouched, derived local,
nothing deleted, nothing pushed. Storage
~92.90GB/100GB.

Evidence (code): the declared slot 14/15 placeholder
loop in apply_render_state sits outside every plan
(phase383 fx-plan comment) and ran up to 4
bc_set_buf per draw, each note_ring_bind (3 ring
compares + ovf verdict lookup) + bc slot compare,
although in steady state the live encoder already
holds the placeholder at those slots.

Fix: ac4_metal_ph1415_plan_hit in the header.
Per-slot skip only when the bc cache still holds
exactly placeholder/0 (lens/VB15 overwrites of slot
15 fail this and re-bind exact prior), the
placeholder is proven non-ring with a negative ovf
verdict still resident at the current membership
gen, and ring identities are unchanged; then
bc_set_buf would only replay red_bind_buf +
ovf_bind_cache_hits, which the skip replays.
Anything else is the exact prior bc_set_buf, and
the plan fills only on that proven state. Counter
ph1415 skip/miss census part2c next to laystate.
Phase229/356/360/361/363-366/368-399 + menu/sound/
control/all14194/wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 5 phase400 asserts
(cc test+metal_backend.c+metal_format.c); census
part2c format/args 159/159; apple.mm shim syntax 94
errors = HEAD phase399 under clang++-23 -D__APPLE__
-Itools/metal-shim -fblocks -ferror-limit=0, zero in
new code. Encode CPU only, phone unproven. Private
test 1.21/121 built from this phase on Hamza's
phase400 order; judge ph1415/sc19/laystate +
clrscan/ibfront/csclrscan/qplan/vbmin/scenestate/
effclr and pres391 present source vs 1.20
(err33/disc64/tornskip64/tout65), else undo
ineffective exactly. After this test no further IPA
until sure it works or Hamza explicitly asks again.
