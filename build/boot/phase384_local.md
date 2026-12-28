# phase384 - keep passes, speed them: last-PSO plan skip, local only
Hamza 2026-12-28: "Keep the pases and speed them up";
phase380 private test 1.20/120 sent, NO further IPA
until sure it works or Hamza explicitly asks again.
No pass removed/merged/skipped. Storage ~92.62GB/100GB
checked, nothing deleted, dirty tools untouched.

Evidence (code, worst 1.19 CB 1084 draws): after the
phase379-383 plan skips, pipeline_for_ctx still rebuilt
the pipeline key on every draw (layout/blend cached_res
ResPtr copies, 8-RT format loop, eff-hash strides
memcmp), then render_pipeline hashed the 56B key,
record_pipeline_key, and a pipelines unordered_map find,
although consecutive draws repeat the exact pipeline
inputs and the map returns the identical PSO object.

Fix: exact input snapshot (ctx uid, VS/PS Res+fn
identity, layout/blend handle+Res slot identity, VB
strides when a layout Res is bound, eff tex/ds identity
+nrtv) + res_gen. Hit returns the identical PSO and
replays repeat census (res-cache, eff-hash + stride
census, pipe-cache hit). Filled only for a non-nil PSO
with VS/PS fn present and shader meta already restored
(ensure_shader_fn repeat is then a no-op); any render/
compute pipeline call (dispatch, bake, compile) and any
pipeline eviction clears the plan, so record last-key
state and the map entry are exactly as at fill. Any
input change misses to the exact prior key build.
Counter psoplan skip/miss census part2c next to fxplan.
Phase229/356-383 + menu/sound/control/all14194/
wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 4 phase384 asserts;
apple.mm shim syntax 21 pre-existing shim errors, zero
new in phase384 lines. Encode CPU only, phone unproven;
judge psoplan skip>>miss with err/disc same-or-better
on a later test Hamza asks for, else undo phase384
exactly. No IPA built/packaged/uploaded/sent, nothing
pushed.
