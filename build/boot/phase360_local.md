# phase360 - keep passes, speed them: CS bind cache - NO IPA
Hamza 2026-12-28: "Keep the pases and speed them up".
No pass removed/merged/skipped. Tasked as phase359;
parallel phase359 68834a6 (layout-less VB guard) landed
mid-work, waited and renumbered, none of its work swept.

Evidence (code + 1.19 phase355): worst CB 113 passes/
1084 draws/13018 binds gpu7761ms, err10-13, disc37
tornskip25. Attachment planes done (stencil, depth356,
color358), CB-short357, layout-less VB359. Remaining
proven encode waste: render binds got a desired-state
cache in phase72/86 (bc_*), compute never did.
impl_dispatch re-encoded PSO + every CB/SRV/sampler/
UAV/placeholder/class bind on EVERY dispatch although
G.cenc persists across dispatches and Metal compute
bindings persist with the encoder, and the placeholder
scan then re-resolved every handle a second time
(tex_of/buf_of/find_res x~90/dispatch) to recompute
bound verdicts the bind loops already knew. Sampler
loop alone re-bound all 16 slots (default sampler)
per dispatch. Same final state, pure encode CPU.

Fix: cc_* desired-state cache mirroring bc_* (identity
+offset per buf/tex/samp slot, PSO, lens/bufinfo
setBytes value caches with slot15/30 cross-invalidation
so a real bind and a setBytes never claim each other's
slot), invalidated in end_encoders with bc_valid.
Bound masks filled by the bind loops; placeholder mask
helper ac4_metal_cs_placeholder_mask (parsed=declared
minus bound, unparsed=full width, host-tested).
note_ring_bind still runs on CB cache hits (phase102),
note_tex_read unchanged, hazard barrier unchanged,
cs_ph_binds counts actual encodes only (1.00 lesson).
Counters csenc/cshit in census part2c. Every dispatch
kept; phase229/356/357/358/359 + menu/sound/control/
all14194/wholegame guarded, no behaviour change by
construction (identical final encoder state).

Host metal_backend_test PASS incl 7 phase360 asserts;
apple.mm syntax: no new errors vs HEAD (identical
pre-existing metal-shim drift set, 55 lines both).
Storage 91,700,539,613 B (~91.70GB/100GB) checked,
nothing deleted, dirty tools untouched, no IPA built/
packaged/uploaded/sent, nothing pushed, derived local
only. Phone unproven until Hamza explicitly asks a
named private test; judge cshit>>0 with err/disc same
or better = encode saving real; cshit=0 or any visual
regression = undo phase360 exactly. Encode CPU only:
this does not claim to fix scene fps/blocks (GPU-bound
worst CB gpu7761ms); next sink remains faulting draw/
resource isolation for err10-13 if 357/359 counters
come back zero on a named test.
