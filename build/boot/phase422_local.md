# phase422 - keep passes, speed them: CS UAV Res+owner no-copy, local only
Hamza: keep the passes and speed them up; 1.21 test
judged blocks/FPS not fixed (menu 17.5fps torn, Cape
Bonavista 2-5fps magenta/grey/black blocks), NO
further IPA until sure it works or Hamza explicitly
asks again. No pass removed/merged/skipped.
Storage 93,355,171,308 bytes (~93.35GB/100GB)
checked 2026-12-29, nothing deleted, dirty
tools/build_fast.sh + untracked join tools/
phase101_budget.py untouched, derived local, no push.
HEAD verified ee0bb09 phase420, no parallel phase422
in tree at start or before commit.

Evidence (code): cs_uav_res_of copied the per-ctx
cs_uav_res/cs_uav_owner ResPtr slots (two shared_ptr
atomic refcount pairs) into caller locals on every
call -- cs_uav_tex_of/cs_uav_tex_buf per declared CS
UAV slot per dispatch, fill_buf_lens, bufinfo count
-- although callers only read Res fields, dispatch
runs under g_mu (every public entry locks it), and
the slots are written only at CT_UAV set, the lazy
fill inside cs_uav_res_of itself, and release/replace
reset in every ctx (grep-proven sites), so no caller
use can race a slot reset, exactly as phase419's SRV
slot pointers / phase412's sampler slot reference.

Fix: ac4_metal_cs_uav_res_nocopy in the header, the
exact phase368 hit condition (bound handle, slot
handle matches, slot Res non-null, not a view with
resource but no owner). Hit returns raw Res*
pointers into the slots with cs_uav_cache_hits
replayed exact; any miss runs the exact prior
find_res fill into the slots and points at the
filled slots, identical Res/owner identity and
usable verdict; out-of-range slot returns nullptrs
(was reset ResPtrs, same reads). Callers
(cs_uav_tex_of, cs_uav_tex_buf, fill_buf_lens,
bufinfo) take Res*; view_len_from_res already
const Res*. Counter csuavnc nocopy/miss (miss
counted on bound-handle calls only, as
cs_uav_cache_miss) census part2d next to stripnc,
104->106 args.
Phase229/356/360/361/363-366/368-421 +
menu/sound/control/all14194/wholegame/save/640x360
guarded; zero-counter undos (391: 357/358/359/362/
367) stay undone, present-source/swap-write
logging kept.

Host metal_backend_test PASS incl 6 phase422
asserts (cc test+metal_backend.c+metal_format.c);
census 2c91/2d106/2e8 format/args exact; apple.mm
shim syntax 94 errors = HEAD ee0bb09 under clang++-23
-D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Encode CPU
only, phone unproven; judge csuavnc nocopy>>miss
with err/disc same-or-better on a later test Hamza
asks for, else undo phase422 exactly. No IPA built/
packaged/uploaded/sent, nothing pushed.
