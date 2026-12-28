# phase372 - keep passes, speed them: pipeline-key derived cache - NO IPA before 380
Hamza 2026-12-28: "Keep the pases and speed them up",
test IPA at phase380. No pass removed/merged/skipped;
372 of the road to 380. Storage checked first
92,062,629,679 B (~92.06GB/100GB), nothing deleted,
dirty tools untouched. Note: tasked as phase371;
parallel phase371 landed first (e655e49, cached
clear/hazard res_key), this renumbered to 372 and
swept none of its work.

Evidence (code + 1.19 worst CB 113 passes/1084 draws/
13018 binds gpu7761ms): pipeline_for_ctx runs per draw
and re-hashed all blend words plus re-derived layout
need[16] by walking every layout elem (vertex_format +
bytes per elem), although words are assigned once in
ac4_metal_create_state and elems once in
ac4_metal_create_input_layout_elems, each on a fresh
Res, and grep shows neither is mutated after publish.
SRV/UAV/sampler/IB/RT/clear-key Res resolution cached
362-371; these derived values never were.

Fix: blend_words_hash + layout_need[16] lazy-cached
inside the Res itself (ac4_metal_derived_cache_hit /
ac4_metal_layout_need_update host-tested), identical
state_fnv/pipeline key by construction. Cache dies
with the Res, so release/replace (new Res, valid=false)
can never serve stale and no sweep is needed. Stride
census and eff[16] hash still run per draw exact prior
(strides vary per mesh). Counter pipehash hits/miss
census part2c next to clearres.
Phase229/356-371 + menu/sound/control/all14194/
wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 6 phase372 asserts;
apple.mm shim syntax errors 21 at HEAD -> 21, zero new
(same error set, line shifts only). No IPA built/
packaged/uploaded/sent, nothing pushed, derived local
only, phone unproven; judge pipehash hits>>miss
err/disc same-or-better on phase380 test, else undo
exactly. Encode CPU only.
