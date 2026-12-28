# phase391 - zero-counter undo + present-source logging, local only
Hamza 2026-12-28 said go ahead. Phase380 private test
1.20/120 tested; NO further IPA until sure it works or
Hamza explicitly asks again. No pass removed/merged/
skipped. HEAD was phase390 580be46, no parallel worker
landed, dirty tools/build_fast.sh + untracked join
tools/phase101_budget.py untouched, derived local,
nothing deleted, nothing pushed.

(1) Undo exactly the zero-counter phases from the 1.20
logs, code/counters/helpers/tests only, PLAN/README
history kept, no blanket revert:
- 357 cbshort c6f8833: declared-CB parse (cb_bytes Res
  field, cb_bytes_by_fnv map, parse/cb_short helpers)
  and the short-CB zero-placeholder branches in
  bind_cb + CS CB loop removed; short CB binds the
  real buffer exact pre-357 (off+16 oob placeholder
  kept). Adapted later references: 381 cb-plan replay
  shrunk 4->3 (cbshort delta dropped), 388 cs-plan
  cb_bytes snapshot + cb-note short check removed,
  cs replay shrunk 9->8, 389 tail untouched.
- 358 colordc 651d2c1: color-unused sig learning
  (streak/sigs/blacklist, pass color masks, end-of-pass
  learning, attach load+store DontCare, write-mask
  scan in apply_render_state, color helpers) removed;
  color attachments exact pre-358 (clear / 0.99 dc
  load / Load + 1.00 store DontCare). 383 fx-plan
  used-color snapshot/OR/fill removed with it.
- 359 genericvb 68834a6: generic-VB stride helper +
  layout-less fetch cap removed; layout-less draws
  unguarded exact pre-359. 385 guard plan adapted:
  layout-less fill caches the unguarded verdict,
  replay shrunk 3->2 (generic-draw delta dropped),
  guard_plan_generic_stride removed.
- 362 omuav 00938d6: OM UAV Res+owner cache (Ctx
  fields, set-time fill, release/replace sweeps,
  buf_view_off helper) removed; OM UAV loop back to
  tex_of/buf_of/buf_view_offset exact pre-362, later
  buf_view_off callers (366 SRV, 368 CS UAV/lens)
  inline the identical offset formula. Adapted:
  369 lens/class om_uav_res_of resolves fresh (same
  Res+owner, same usable/fallback contract), 371/390
  clear scan resolves OM slots fresh for completeness/
  key (not counted in clear_res_cache_hits replay),
  386 set-time skip is same-handle only for OM UAV.
- 367 ibown cc2f044: IB owner cache (field, fill,
  span-cache owner use, helper, release/replace/
  shutdown/alias resets) removed; span owner back to
  ibr else buf_of exact pre-367.
Counters cbshort/colordc/genericvb/omuav/ibown gone
from src/ (grep clean; only this note + PLAN/README
history mention them). Phase229 DontCare/fault guard
and phases356/360/361/363-366/368-390 kept; menu/
sound/control/all14194/wholegame/save/640x360
guarded. Behaviour returns to exact pre-phase for
the five undone pieces only.

(2) Present-source logging, cheap, no behaviour
change, every pass kept: note_present_src names the
presented RT/texture at the present index (pre-
increment, same convention as log113_last_blit):
AC4PRES391 present/reason/outcome (blit/tornskip/
retry/notex/nodrawable/fmtmismatch/noenc/background)
h/swap_h/uid/kind/resource/fmt/size/samples/tex ptr/
content_gen, drawable size/fmt, frame_state/dirty/
inflight, err=cb_errors disc=seg_discards tornskip
perr=present_cb_errors, firsterr present/code/topkey
and faulttop key/repeat/distinct - so a glyph/cyan/
staircase frame can be tied to its source texture
and to fault key 028ab90024cb6659 / first-error
present2084 state. Bounded by host-tested
ac4_metal_present_src_reason: sample first4 + every
128th, source-identity change (rate-limit 32),
torn/discarded (rate-limit 16), first-error newly
recorded (once). Census part2c pres391 logs/changes/
torn-presents + src last h/uid/fmt/wxh every census.

Host metal_backend_test PASS incl 11 phase391 asserts
(cc test+metal_backend.c+metal_format.c); census
part2c format/args 141/141; apple.mm shim syntax 94
errors = same count/set as HEAD phase390 under
clang++-23 -D__APPLE__ -Itools/metal-shim -fblocks
-ferror-limit=0, zero in new code. Phone unproven;
judge on a later test Hamza asks for: pres391 lines
name the presented source at torn/first-error
presents, err/disc same-or-better with the five
zero-counter phases out. No IPA built/packaged/
uploaded/sent, nothing pushed.
