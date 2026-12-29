# phase416 - keep passes, speed them: CB-plan gen shortcut, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed (menu 17.5fps torn, Cape
Bonavista 2-5fps magenta/grey/black blocks), NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Tasked
as phase414; parallel phase414 (a1c478a, census
part2c split) and phase415 (c36470d, swap-write
census) landed during inspection, waited and
renumbered to 416, none of their work swept.
Storage 93,276,469,977 bytes (~93.28GB/100GB)
checked 2026-12-29, nothing deleted, dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.

Evidence (code): the phase381 CB plan re-compared
every declared VS/PS CB slot (h/Res/ring_buf/
ring_off/ring_valid + bind ring snapshot, up to
28 slots x 8 fields) on every draw after the head
matched, although VS/PS CbBind fields mutate only
in replay CT_CB (grep: sole c.cb assignment site;
phase386 identical-handle skip rewrites only the
ring snapshot), Res ring fields mutate only at the
phase410 sites bumping G.ring_gen (update rename/
backing, map backing, unmap), and release/replace
reset cb[].res in every ctx and bump res_gen.
Encoder end invalidates cb_plan_valid; clear-state
mints a fresh ctx uid. Shader declared masks are
recorded in the plan because a shader Res mask can
be rewritten at meta restore (grep: parse + meta
restore are the sole slots_parsed/slot_buf_mask
writes), so mask identity is part of the head.

Fix: new per-ctx cb_input_gen, bumped in CT_CB
only on an actual VS/PS change (re-resolve write,
or ring-snapshot change on the phase386 skip;
identical re-set does not bump). Gen hit (plan
valid + ctx uid/cb_input_gen/ring_gen/res_gen +
VS/PS shader identity + declared masks +
placeholder, ac4_metal_cb_gen_hit) skips the
compare loop and takes the identical phase381 hit
path (same census replay); any mismatch runs the
exact prior compare, and an exact hit or fill
refreshes the recorded gens/masks. Extra gen bumps
only force exact-prior compares. Counter cbgen
skip/miss (miss counted on plan-valid draws only)
census part2d next to guardgen, 94->96 args.
Phase229/356/360/361/363-366/368-415 +
menu/sound/control/all14194/wholegame/save/640x360
guarded; zero-counter undos (391: 357/358/359/362/
367) stay undone, present-source/swap-write
logging kept.

Host metal_backend_test PASS incl 8 phase416
asserts (cc test+metal_backend.c+metal_format.c);
census part2d format/args 96/96 (HEAD 94/94, +2/+2,
all other parts unchanged); apple.mm shim syntax
94 errors = HEAD c36470d under clang++-23
-D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU
only, phone unproven; judge cbgen skip>>miss with
err/disc same-or-better on a later test Hamza asks
for, else undo phase416 exactly. No IPA built/
packaged/uploaded/sent, nothing pushed.
