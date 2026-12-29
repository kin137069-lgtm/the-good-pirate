# phase411 - keep passes, speed them: VB-plan gen shortcut completed, local only
Hamza: keep the passes and speed them up; phase400
private test 1.21/121 sent, NO further IPA until sure
it works or Hamza explicitly asks again. No pass
removed/merged/skipped. Tasked as phase410; a
parallel phase410 (ac415d9, VB Res no-copy) landed
mid-work and swept this phase's uncommitted VB-plan
generation code into its commit without its census
counter or host asserts. Renumbered to 411: this
phase wires the vbgen census counter + asserts and
records the proof; no other work swept. Storage
93,266,333,997 bytes (~93.27GB/100GB) checked
2026-12-29, nothing deleted, dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.

Evidence (code): the phase380 VB plan re-compared
16 VB slots (h/offset/stride/Res/ring_offset) on
every draw after the head identity (layout Res +
used-mask) matched. VB h/Res written only in replay
CT_VB (grep-proven sole assignment site; re-resolve
bumps vb_input_gen phase395, phase386 skip = no
change), stride change bumps it (phase409), actual
offset change now bumps it too. Res ring_offset
mutates only at grep-proven ring sites (update
rename/backing, map backing, unmap), each now
bumping G.ring_gen. Release/replace covered by
res_gen, clear-state mints fresh ctx uid.

Fix (code in ac415d9, completed here): gen hit
(head same + ctx uid/vb_input_gen/ring_gen/res_gen,
ac4_metal_vb_gen_hit) skips the 16-slot loop and
takes the identical phase380 hit path; any mismatch
runs the exact prior compare, exact hit/fill
refreshes recorded gens. Extra gen bumps only force
exact-prior compares. Counter vbgen skip/miss census
part2c next to vbresnc (this phase). Phase229/356/
360/361/363-366/368-410 + menu/sound/control/
all14194/wholegame/save/640x360 guarded;
zero-counter undos (391: 357/358/359/362/367) stay
undone (grep 0 in src/).

Host metal_backend_test PASS incl 7 phase411 asserts
(cc test+metal_backend.c+metal_format.c); census
part2c format/args 181/181 (HEAD 179/179, +2/+2);
apple.mm shim syntax 94 errors = HEAD ac415d9 under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero new (apple.mm untouched here).
Encode CPU only, phone unproven; judge vbgen
skip>>miss with err/disc same-or-better on a later
test Hamza asks for, else undo the vb-gen code in
ac415d9 + this phase exactly. No IPA built/packaged/
uploaded/sent, nothing pushed.
