# phase419 - keep passes, speed them: SRV Res+owner no-copy, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed (menu 17.5fps torn, Cape
Bonavista 2-5fps magenta/grey/black blocks), NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped.
Storage 93,353,967,676 bytes (~93.35GB/100GB)
checked 2026-12-29, nothing deleted, dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.

Evidence (code + 1.20 logs): srv_res_of copied the
per-ctx srv_res/srv_owner ResPtr slots (two
shared_ptr atomic refcount pairs) into caller locals
on every call -- per declared tex/buf slot in
bind_srv_sampler on bind-plan miss, the class loops
and fill_buf_lens -- although callers only read Res
fields, the draw runs under g_mu, and the slots are
written only at CT_SRV set, the lazy fill inside
srv_res_of itself, and release/replace reset in
every ctx (grep-proven sites), so no caller use can
race a slot reset, exactly as phase412's sampler
slot reference. SRV cache hits engaged 995162 times
in 1.20, proving the path hot on device.

Fix: ac4_metal_srv_res_nocopy in the header, the
exact phase366 hit condition (bound handle, slot
handle matches, slot Res non-null, not a view with
resource but no owner). Hit returns raw Res*
pointers into the slots with srv_res_cache_hits
replayed exact; any miss runs the exact prior
find_res fill into the slots and points at the
filled slots, identical Res/owner identity and
usable verdict. Callers (srv_tex_of, srv_tex_buf,
fill_buf_lens) take Res*; view_len_from_res takes
const Res* (CS/OM-UAV callers pass .get(), same
reads). Counter srvresnc nocopy/miss (miss counted
on bound-handle calls only, as srv_res_cache_miss)
census part2d next to csgen, 100->102 args.
Phase229/356/360/361/363-366/368-418 +
menu/sound/control/all14194/wholegame/save/640x360
guarded; zero-counter undos (391: 357/358/359/362/
367) stay undone, present-source/swap-write
logging kept.

Host metal_backend_test PASS incl 6 phase419
asserts (cc test+metal_backend.c+metal_format.c);
census 2c91/2d102/2e8 format/args exact; apple.mm
shim syntax 94 errors = HEAD cccbb9a under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU
only, phone unproven; judge srvresnc nocopy>>miss
with err/disc same-or-better on a later test Hamza
asks for, else undo phase419 exactly. No IPA built/
packaged/uploaded/sent, nothing pushed.
