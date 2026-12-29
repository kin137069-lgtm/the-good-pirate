# phase413 - keep passes, speed them: guard-plan gen shortcut, local only
Hamza: keep the passes and speed them up; phase400
private test 1.21/121 sent, NO further IPA until sure
it works or Hamza explicitly asks again. No pass
removed/merged/skipped. Tasked as phase412; a
parallel phase412 (922563a, sampler Res no-copy)
landed mid-inspection, waited and renumbered to
413, none of its work swept. Storage
93,273,279,256 bytes (~93.27GB/100GB) checked
2026-12-29, nothing deleted, dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.

Evidence (code): the phase385 fetch-guard cap plan
re-compared 16 VB slots (h/offset/stride/Res/
ring_buf/buf/ring_offset/byte_width/ring_valid) on
every draw after the head identity (layout handle+
Res, VS+fn when generic) matched. VB h/Res/stride/
offset are named by ctx uid + vb_input_gen exactly
as phase410 proved (replay CT_VB sole assignment
site; re-resolve, stride change and offset change
bump vb_input_gen; phase386 skip = no change).
ring_buf/ring_offset/ring_valid mutate only at the
grep-proven ring sites bumping G.ring_gen (phase410:
update rename/backing, map backing, unmap). Res buf
and bdesc are written only at buffer create before
publish (grep: sole r->buf / r->bdesc sites, plus
the create-failure r->buf=nil). Release/replace
reset vb[].res in every ctx and bump res_gen;
clear-state mints a fresh ctx uid.

Fix: gen hit (head same + ctx uid/vb_input_gen/
ring_gen/res_gen, ac4_metal_guard_gen_hit) skips
the 16-slot loop and takes the identical phase385
hit path (same caps, span re-checks, census replay);
any mismatch runs the exact prior compare, and an
exact hit or fill refreshes the recorded gens.
Extra gen bumps only force exact-prior compares.
Counter guardgen skip/miss census part2c next to
vbgen. Phase229/356/360/361/363-366/368-412 +
menu/sound/control/all14194/wholegame/save/640x360
guarded; zero-counter undos (391: 357/358/359/362/
367) stay undone (grep 0 in src/), present-source
logging kept.

Host metal_backend_test PASS incl 7 phase413 asserts
(cc test+metal_backend.c+metal_format.c); census
part2c format/args 185/185 (HEAD 183/183, +2/+2);
apple.mm shim syntax 94 errors = HEAD 922563a under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero new. Encode CPU only, phone
unproven; judge guardgen skip>>miss with err/disc
same-or-better on a later test Hamza asks for, else
undo phase413 exactly. No IPA built/packaged/
uploaded/sent, nothing pushed.
