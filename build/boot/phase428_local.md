# phase428 - keep passes, speed them: RT Res+owner no-copy, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed (menu 17.5fps torn, Cape
Bonavista 2-5fps magenta/grey/black blocks), NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Tasked
as phase427; parallel phase427 (d326726, dc-sig PS
Res no-copy) was uncommitted in the same tree
mid-inspection, waited for it to land and renumbered
to 428, none of its work swept. Storage
93,405,199,628 bytes (~93.40GB/100GB) checked
2026-12-29, nothing deleted, dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.

Evidence (code + 1.20 logs): rt_tex_of, on every
eff-plan-miss target slot, copied rt_res/rt_owner
ResPtr slots BY VALUE (two shared_ptr atomic
refcount pairs per slot; rt749856 in 1.20 proves
the RT path hot) only to read kind/tex, under g_mu.
Slots are written only by this lazy fill and
release/replace reset in every ctx (grep-proven),
so no use can race a slot reset.

Fix: ac4_metal_rt_res_nocopy in the header, exact
phase370 rt_cache_hit condition. Hit returns raw
Res* into the slots, rt_res_cache_hits exact; miss
exact prior find_res fill, then points at the filled
slots. Identical Res/owner identity and tex either
way; owner-itself-a-view still falls back to tex_of
recursion exact prior. Counter rtresnc nocopy/miss
census part2d next to dcsignc, 118->120 args.
Phase229/356/360/361/363-366/368-427 +
menu/sound/control/all14194/wholegame/save/640x360
guarded; zero-counter undos (391: 357/358/359/362/
367) stay undone, present-source/swap-write logging
kept.

Host metal_backend_test PASS incl 6 phase428
asserts (cc test+metal_backend.c+metal_format.c);
census 2c91/2d120/2e8 format/args exact; apple.mm
shim syntax 94 errors = HEAD d326726 under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU
only, phone unproven; judge rtresnc nocopy>>miss
with err/disc same-or-better on a later test Hamza
asks for, else undo phase428 exactly. No IPA
built/packaged/uploaded/sent, nothing pushed.
