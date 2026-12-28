# phase379 - keep passes, speed them: recorded-key cache - NO IPA before 380
Hamza 2026-12-28: "Keep the pases and speed them up",
test IPA at phase380. No pass removed/merged/skipped;
379 of the road to 380. Storage checked first
92,072,698,628 B (~92.07GB/100GB), nothing deleted,
dirty tools untouched. HEAD was ce5d4c4 phase378 at
start; a parallel agent's in-flight PS UAV plan skip
(code+asserts+uavplan census, also labelled phase379)
landed in the same files during this work and was
swept into this commit, guarded as part of 379;
combined tree re-verified PASS, syntax 21->21.

Evidence (code + 1.19 worst CB 113 passes/1084 draws/
13018 binds gpu7761ms): render_pipeline/compute_pipeline
run per draw/dispatch and called record_pipeline_key
before hashing the key for pipelines.find. Round3's
last-key memcmp only skips consecutive repeats; every
non-consecutive repeat (alternating pipelines, the
normal scene case) paid a second full 14-word key hash
inside rec_key_set.insert plus an unordered_set probe,
although the caller was about to compute the identical
hash itself and recorded keys are never erased
(grep-proven: rec_key_set insert + reads only, no
erase/clear; rec_keys append-only, cap 8192).

Fix: caller hashes once and passes h in; direct-mapped
256-entry recorded-key cache in Global keyed by that
hash (slot (h^(h>>16))&255), filled only after
rec_key_set.insert confirms the key recorded, full-key
memcmp guards collisions. Hit skips the insert exactly
(key recorded forever); miss is exact prior insert +
slot fill; 8192 cap check and last-key check stay
first, in prior order. Identical recorded set/order.
Counter reckey hits/miss census part2c next to
pscensus (format/args +2/+2; consecutive last-key
repeats counted in neither, as before).
Phase229/356-378 + menu/sound/control/all14194/
wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 6 phase379 asserts;
apple.mm shim syntax errors 21 at HEAD -> 21, zero new
(documented APPLE_BUILD.md command). No IPA built/
packaged/uploaded/sent, nothing pushed, derived local
only, phone unproven; judge reckey hits>>miss
err/disc same-or-better on phase380 test, else undo
exactly. Encode CPU only.
