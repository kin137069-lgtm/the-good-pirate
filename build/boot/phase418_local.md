# phase418 - keep passes, speed them: CS-plan gen shortcut, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed (menu 17.5fps torn, Cape
Bonavista 2-5fps magenta/grey/black blocks), NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Tasked
as phase417; parallel phase417 (9a22dee, scene-census
verdict cache) landed during inspection, waited and
renumbered to 418, none of its work swept.
Storage 93,176,411,089 bytes (~93.18GB/100GB)
checked 2026-12-29, nothing deleted, dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.

Evidence (code): the phase388 CS plan re-compared
all 76 slots (CB14 + SRV31 + UAV15 + sampler16,
handle/Res/owner/derived tex/buf/view inputs per
slot) on every dispatch after the head matched,
although every Ctx field it reads is written only
in replay CT_CB/CT_SRV/CT_SAMPLER/CT_UAV (grep:
sole assignment sites; lazy srv/cs-uav/sampler
fills are no-ops on a filled plan's complete slots
per phase388 slot_ok), Res tex/buf/desc/format/
kind/sampler_state fields are written only on a
fresh Res before registration (grep), Res ring
fields only at the phase410 ring_gen sites, and
release/replace reset the ctx Res caches and bump
res_gen. Encoder end invalidates cs_plan_valid;
clear-state mints a fresh ctx uid.

Fix: cs_input_gen (phase393: CS SRV/UAV handle
change) now also bumps on any CS CB/SRV/sampler/
UAV re-resolve write in replay and on any CS CB
ring-snapshot change on the phase386 skip, so a
same-handle re-set after a later create (sampler
Res filled after set-before-create) is named too.
Gen hit (plan valid + ctx uid/CS Res/placeholder/
default-sampler head + cs_input_gen + ring_gen +
res_gen, ac4_metal_cs_gen_hit) skips the 76-slot
compare and takes the identical phase388 hit path
(same census replay + note_ring_bind/note_tex_read
side effects, cstail gate unchanged); any mismatch
runs the exact prior compare, and an exact hit or
fill refreshes the recorded gens. Extra gen bumps
only force exact-prior compares. Counter csgen
skip/miss (miss counted on plan-valid dispatches
only) census part2d next to scenegen, 98->100 args.
Phase229/356/360/361/363-366/368-417 +
menu/sound/control/all14194/wholegame/save/640x360
guarded; zero-counter undos (391: 357/358/359/362/
367) stay undone, present-source/swap-write
logging kept.

Host metal_backend_test PASS incl 7 phase418
asserts (cc test+metal_backend.c+metal_format.c);
census 2c91/2d100/2e8 format/args exact; apple.mm
shim syntax 94 errors = HEAD 9a22dee under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU
only, phone unproven; judge csgen skip>>miss with
err/disc same-or-better on a later test Hamza asks
for, else undo phase418 exactly. No IPA built/
packaged/uploaded/sent, nothing pushed.
