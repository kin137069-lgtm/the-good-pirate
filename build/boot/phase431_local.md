# phase431 - keep passes, speed them: clear-key Res raw read, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed (menu 17.5fps torn, Cape
Bonavista 2-5fps magenta/grey/black blocks), NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped. Storage
93,407,404,820 bytes (~93.41GB/100GB) checked
2026-12-29, nothing deleted, dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.

Evidence (code): res_key/clear_key_of copied the
ResPtr out of G.res (shared_ptr atomic refcount
pair) on every call -- per pass attach (eff RT/DSV
pending-clear lookup), per guest clear, and per
handle in the hazard clear scans -- only to read
kind/resource/view-subset fields, and
eff_has_pending_clear copied per RTV/DSV on its
phase397 plan miss. All callers run under g_mu
(same lock phase429 raw reads rely on; G.res
mutated only under it) and read fields in-call
only, so find_res_raw gives the identical Res/key.

Fix: res_key/clear_key_of/eff_has_pending_clear
raw read, clear_key_of_res takes const Res*, +
ac4_metal_clear_key_nocopy in the header. Null Res
keeps exact prior handle-as-key (counted miss).
Counter clrkeync nocopy/miss census part2d next to
ensfnnc, 124->126 args. Phase229/356/360/361/
363-366/368-430 + menu/sound/control/all14194/
wholegame/save/640x360 guarded; zero-counter undos
(391: 357/358/359/362/367) stay undone,
present-source/swap-write logging kept.

Host metal_backend_test PASS incl 3 phase431
asserts (cc test+metal_backend.c+metal_format.c);
census 2c91/2d126/2e8 format/args exact; apple.mm
shim syntax 94 errors = HEAD 780f11e under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU
only, phone unproven; judge clrkeync nocopy>>miss
with err/disc same-or-better on a later test Hamza
asks for, else undo phase431 exactly. No IPA
built/packaged/uploaded/sent, nothing pushed.
