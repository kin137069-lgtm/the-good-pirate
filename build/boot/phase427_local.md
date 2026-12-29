# phase427 - keep passes, speed them: dc-sig PS Res no-copy, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed (menu 17.5fps torn, Cape
Bonavista 2-5fps magenta/grey/black blocks), NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. 15-min
stuck-check respawn on phase426 (b168d9c); no
parallel phase landed mid-work. Storage
93,405,199,628 bytes (~93.40GB/100GB) checked
2026-12-29, nothing deleted, dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.

Evidence (code): ensure_render_encoder, on every new
pass (pass break, not encoder reuse), copied the
shader_res[PS] ResPtr slot BY VALUE (shared_ptr
atomic refcount pair per pass) only to read fnv for
the phase229 dc_sig, under g_mu. shader_res slots
are written only by cached_res fills (VS/PS/CS
paths), stage_res_of lazy fill, and release/replace
clear_slot in every ctx (grep-proven), so no use
can race a slot reset.

Fix: ac4_metal_dc_sig_res_cached in the header,
exact prior ternary condition slot_h==h (incl.
0==0, whose slot value is referenced as-is). Hit
references the slot in place; miss exact prior
find_res held in a local. Identical Res identity,
fnv, dc_sig and phase229 DontCare-learn verdict
either way, no other counter touched. Counter
dcsignc nocopy/miss census part2d next to pass1nc,
116->118 args. Phase229/356/360/361/363-366/
368-426 + menu/sound/control/all14194/wholegame/
save/640x360 guarded; zero-counter undos (391:
357/358/359/362/367) stay undone, present-source/
swap-write logging kept.

Host metal_backend_test PASS incl 5 phase427
asserts (cc test+metal_backend.c+metal_format.c);
census 2c91/2d118/2e8 format/args exact; apple.mm
shim syntax 94 errors = HEAD b168d9c under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU
only, phone unproven; judge dcsignc nocopy>>miss
with err/disc same-or-better on a later test Hamza
asks for, else undo phase427 exactly. No IPA
built/packaged/uploaded/sent, nothing pushed.
