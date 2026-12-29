# phase394 - keep passes, speed them: quarantine verdict cache, local only
Hamza 2026-12-28: "Keep the pases and speed them up";
phase380 private test 1.20/120 sent and tested, NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Storage
92,880,289,585 bytes (~92.88GB/100GB) checked,
nothing deleted, dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched,
derived local, nothing pushed. A parallel phase394
(vbmin scan skip) landed in the same tree mid-work,
then extracted its own work; none swept, its test
tail truncation restored exact from HEAD.

Evidence (code + 1.20 logs): quarantined() scanned
all 8 atomic q_keys slots on every draw and dispatch
(~340k draws in 1.20) although qkeys stayed 0 the
whole run and q_keys mutate only by CAS 0->cand in
the completion handler (grep-proven sole write site,
never cleared).

Fix: ac4_metal_q_plan_slot/hit in the header;
direct-mapped 256-entry verdict cache keyed by the
exact draw/dispatch key, tagged with q_gen (bumped
after a successful CAS). Same key+gen = identical
verdict, skip the 8 atomic loads; miss scans exact
prior and fills with the gen read BEFORE the scan,
so a CAS+bump mid-scan leaves a stale gen and the
next call rescans. The CAS-before-bump window
returning a cached false is the same race the prior
scan had. Counter qplan skip/miss census part2c
next to csclrscan.

Guarded: phase229 + 356/360/361/363-366/368-393,
menu/sound/control/all14194/wholegame/save/640x360.
Host metal_backend_test PASS incl 6 phase394
asserts; census part2c format/args 147/147;
apple.mm shim syntax 94 errors = HEAD phase393,
zero new. Encode CPU only, phone unproven; judge
qplan skip>>miss with err/disc same-or-better and
qskip unchanged on a later test Hamza asks for,
else undo phase394 exactly. No IPA built/packaged/
uploaded/sent, nothing pushed.
