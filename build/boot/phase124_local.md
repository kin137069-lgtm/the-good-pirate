# phase124 local - lens15 vs VB15 collision - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 88.74GB/100GB at start.

Proven in code order (not guess): ac4_buf_lens binds
vertex buffer(15) - dxbc2msl buffer(15), 4 VS of 14194
MSL declare it, setVertexBytes atIndex:15 inside bind
plan - then VB loop bound stream slot15 (clamped
slot>=16 too) at 30-15=15 AFTER it. A lens VS with
slot15/clamped layout read VB bytes as lens (wrong
structured bounds, page-fault class); missing VB15
placeholder also overwrote lens. Terrain fault VS
028ab900 declares no lens (phase123), so NOT claimed
as 1.17 fault; occurrence unproven, closes collision.

Fix without touching guarded MSL: buffer(14) declared
by zero of 14194 MSL (CB0-13, lens15, structured
16-30). ac4_metal_vb_buffer_index: slot15+ -> 14,
slots0-14 exact prior 30..16. Descriptor attributes/
layouts + VB/placeholder binds use it; no slot maps
to 15. Guarded systems untouched, phase121-123 kept,
phase120 stays undone.

Host: metal_backend_test PASS incl phase124 asserts
(index 0->30, 14->16, 15->14, 31->14, none==15).
Phone FPS/frames NOT proven, faulting resource still
unisolated, no claim, no IPA.
