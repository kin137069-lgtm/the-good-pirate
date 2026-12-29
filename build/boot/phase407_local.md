# phase407 - keep passes, speed them: eff-plan generation shortcut, local only
Hamza: keep the passes and speed them up; phase400
private test 1.21/121 sent, NO further IPA until sure
it works or Hamza explicitly asks again. No pass
removed/merged/skipped. Tasked as phase406; parallel
phase406 b4fc96b landed during inspection (uncommitted
in tree when found, waited for it), renumbered to
407, none of its work swept. Storage 93,264,211,495
bytes (~93.26GB/100GB) checked 2026-12-29, nothing
deleted, dirty tools/build_fast.sh + untracked join
tools/phase101_budget.py untouched, derived local,
nothing pushed.

Evidence (code): the phase387 eff-RT plan re-compared
8 RTV handles + 9 rt-cache slots (handle/Res/owner/
derived-tex identity) on every draw although
rtv/nrtv/dsv mutate only in replay CT_RT (identical
re-set deduped, no write) and CT_RT_UAV non-KEEP
(grep-proven sole assignment sites), and clear-state
mints a fresh ctx uid. The rt Res/owner cache fills
only in rt_tex_of for the bound handle and clears
only on release/replace, both res_gen bumps. Res->tex
is written only on a fresh Res in a create fn before
registration; replacing a registered handle bumps
res_gen (note_res_replace). Consecutive draws repeat
targets (phase387 eff_plan_skip exists for exactly
that), so the compare re-proved an unchanged snapshot.

Fix: per-ctx rt_input_gen bumped only on an actual
rtv/nrtv/dsv change (CT_RT non-dedup path, CT_RT_UAV
non-KEEP diff), ac4_metal_eff_gen_hit in the header.
Gen hit (valid + same ctx uid/rt_input_gen/res_gen)
skips the compare and takes the identical phase387
hit path; any mismatch runs the exact prior compare,
and an exact hit or fill refreshes the recorded
identity. Counter effgen skip/miss census part2c
next to psores. Phase229/356/360/361/363-366/368-406
+ menu/sound/control/all14194/wholegame/save/640x360
guarded; zero-counter undos (391: 357/358/359/362/367)
stay undone.

Host metal_backend_test PASS incl 6 phase407 asserts
(cc test+metal_backend.c+metal_format.c); census
part2c format/args 173/173 (HEAD 171/171, +2/+2);
apple.mm shim syntax 94 errors = HEAD b4fc96b under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU only,
phone unproven; judge effgen skip>>miss with
err/disc same-or-better on a later test Hamza asks
for, else undo phase407 exactly. No IPA built/
packaged/uploaded/sent, nothing pushed.
