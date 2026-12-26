# phase120 local compute bind cache - NO IPA
Hamza Yes edit+host-test metal backend. Local only, no IPA
built/packaged/uploaded/sent until sure it works.

Cause (audit): impl_dispatch re-encoded pso + CB/SRV/
sampler/UAV/placeholder/class/bytes every dispatch, 16
sampler encodes floor, up to ~81/dispatch, no cache unlike
render bc-cache phase72.

Fix: cbc_* mirror bc-cache for live compute encoder,
identity+offset per buf/tex/samp slot, pso, lens15/bufinfo30
bytes value cache (setBuffer15/30 invalidates bytes and
vice versa), invalidated end_encoders, note_ring_bind on
hits (phase102), declared sampler slots only when parsed
(phase93 lesson, unparsed full scan). Exact same final
binding state. Stats cs_enc_binds/cs_red_binds, session
v120=csenc/csred.

Numbers (host model in metal_backend_test): 10 identical
dispatches x40 binds = 400 encodes before; after 40
encodes + 360 redundant hits. Sampler floor 16/dispatch
-> declared-only + cache hits on repeats.
Host metal_backend_test PASS incl phase120 asserts.
Apple .mm not host-compilable here; helpers mirror proven
bc_set_* shapes, no new Metal API.
Guarded: sound/menu/control/disclaimer/14194/autostart/
skip-hold/torn/hazard/OOB/IB/save/wg untouched.
Phone FPS/blocks NOT proven, dispatch=0 in 1.16 pics so
this alone does not fix scene 4fps; no claim, no IPA.
