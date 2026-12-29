# phase409 - keep passes, speed them: PSO-plan generation shortcut, local only
Hamza: keep the passes and speed them up; phase400
private test 1.21/121 sent, NO further IPA until sure
it works or Hamza explicitly asks again. No pass
removed/merged/skipped. Tasked as phase408; parallel
phase408 be14f02 landed during inspection (uncommitted
in tree when found, waited for it), renumbered to
409, none of its work swept. Storage 93,264,661,084
bytes (~93.26GB/100GB) checked 2026-12-29, nothing
deleted, dirty tools/build_fast.sh + untracked join
tools/phase101_budget.py untouched, derived local,
nothing pushed.

Evidence (code): the phase384 PSO plan re-compared
16 VB strides + 8 eff tex pointers on every draw
after the head identity (ctx uid, VS/PS Res+fn+
meta_restored_once, layout/blend handle+res_h+Res,
nrtv, ds tex) already matched. VB stride is written
only in replay CT_VB (grep-proven sole assignment
site); handle re-resolve already bumped vb_input_gen
(phase395) but a stride-only change did not. Eff
tex[8] derives from rtv/dsv + rt Res/owner cache
exactly as phase407 proved (targets mutate only in
CT_RT/CT_RT_UAV bumping rt_input_gen, cache clears
only on release/replace = res_gen bumps, Res->tex
written only pre-registration). VB/CB/guard plans
were rejected for this: their snapshots include
ring_buf/ring_offset/ring_valid, which mutate in
map/unmap/update-rename outside replay with no gen
bump, so a gen shortcut there would be unproven.

Fix: CT_VB bumps vb_input_gen on an actual stride
change (extra bumps only force exact-prior vbmin
and plan compares, never skip work). Recorded
pso_gen_vb/rt_input_gen at fill; gen hit (head
same + valid + ctx uid/vb_input_gen/rt_input_gen/
res_gen, ac4_metal_pso_gen_hit in header) skips
both loops and takes the identical phase384 hit
path; any mismatch runs the exact prior compare,
and an exact hit or fill refreshes the recorded
gens. Counter psogen skip/miss census part2c next
to ibres. Phase229/356/360/361/363-366/368-408
+ menu/sound/control/all14194/wholegame/save/640x360
guarded; zero-counter undos (391: 357/358/359/362/367)
stay undone.

Host metal_backend_test PASS incl 7 phase409 asserts
(cc test+metal_backend.c+metal_format.c); census
part2c format/args 177/177 (HEAD 175/175, +2/+2);
apple.mm shim syntax 94 errors = HEAD be14f02 under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU only,
phone unproven; judge psogen skip>>miss with
err/disc same-or-better on a later test Hamza asks
for, else undo phase409 exactly. No IPA built/
packaged/uploaded/sent, nothing pushed.
