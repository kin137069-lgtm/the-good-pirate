# phase444 - keep passes, speed them: clear tex+key single raw resolve, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed (menu 17.5fps torn, Cape
Bonavista 2-5fps magenta/grey/black blocks), NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped.
Storage 93,436,267,667 bytes (~93.44GB/100GB)
checked 2026-12-29, nothing deleted, dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.
A parallel worker's phase444 update-Res hunks were
in the same tree mid-work; only the clear hunks
below were staged/committed, theirs left unstaged
and unswept to renumber as the next phase.

Evidence (code): impl_clear_rtv and
impl_clear_uav_inner each did tex_of(h) then
clear_key_of(h) for the same handle under g_mu -
two G.res hash finds plus RK_VIEW recursion in
tex_of - only to read the tex and the view-subset
clear key.

Fix: one find_res_raw per clear. tex_of_raw walk
mirrors tex_of exactly: stop at first RK_VIEW with
its own tex, else leaf tex; missing/null link =
nil. Key = clear_key_of_res(h, r), identical;
res_raw census replayed exact per visited level,
clear_key census exact per call. Fallback-
swapchain RTV (rtv repointed) keeps exact prior
clear_key_of(new handle). Counter clrresnc
nocopy/miss in census part2e next to swap415,
8->10 args; part2d stays 150 (no FORMAT-NIL
growth toward the 159 that broke in 1.21).
Phase229/356/360/361/363-366/368-443 +
menu/sound/control/all14194/wholegame/save/
640x360 guarded; zero-counter undos (391:
357/358/359/362/367) stay undone, present-source/
swap-write logging kept.

Host metal_backend_test PASS incl 3 phase444
asserts (staged copies: cc test+metal_backend.c+
metal_format.c); census 2c91/2d150/2e10 format/
args exact; apple.mm shim syntax 94 errors =
HEAD phase443, zero in new code. Encode CPU only,
phone unproven; judge clrresnc nocopy+miss =
clearRTV+clearUAV calls with err/disc same-or-
better on a later test Hamza asks for, else undo
phase444 exactly. No IPA built/packaged/uploaded/
sent, nothing pushed.
