# phase364 - keep passes, speed them: EffRT resolved-tex reuse - NO IPA
Hamza 2026-12-28: "Keep the pases and speed them up".
No pass removed/merged/skipped. Tasked as phase363;
parallel phase363 c460912 (VB cached-Res use) landed
mid-work, waited and renumbered, none of its work swept.
NO IPA: Hamza choice pending (standing rule no IPA
until 1000% sure / he explicitly asks a named test).

Evidence (code + 1.19): worst CB 113 passes/1084 draws/
13018 binds gpu7761ms, err10-13 disc37 tornskip25.
effective_rt already tex_of'd every RTV/DSV handle per
draw (find_res + view recursion), then pipeline_for_ctx,
pass_matches, ensure_render_encoder (dc_sig, attach,
pass_tex snapshot) and apply/census/scissor first-tex
each tex_of'd the same handles again: ~4 resolves of
the same attachment set per draw, pure encode CPU,
same class as phase362/363.

Fix: EffRT carries tex[8]/ds_tex resolved once in
effective_rt (fallback swapchain tex carried too, stale
slots nilled); all downstream sites reuse them, zero
extra finds. First-attachment pick via host-tested
ac4_metal_eff_first_is_ds (nrtv>0 = RT0 even if nil,
no DS fallthrough, exact prior ternary). Counter
efftex in census part2c next to vbres. Identical
attachments/pipeline formats/dc_sig/pass identity by
construction; phase229/356-363 + menu/sound/control/
all14194/wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 3 phase364 asserts.
apple.mm syntax check via metal shim: 23 pre-existing
shim errors, none in edited ranges (not claimed rc0).
Storage 91,711,772,083 B (~91.71GB/100GB) checked,
nothing deleted, dirty tools untouched, no IPA built/
packaged/uploaded/sent, nothing pushed, derived local
only. Phone unproven until Hamza explicitly asks a
named private test; judge efftex~=draws with err/disc
same or better = encode saving real; efftex=0 or any
visual regression = undo phase364 exactly. Encode CPU
only: no scene-fps/blocks claim (GPU-bound worst CB).
