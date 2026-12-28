# phase359 - keep passes, speed them: layout-less VB guard - NO IPA
Hamza 2026-12-28: "Keep the pases and speed them up" +
15min idle check restarted (parent). No pass removed/
merged/skipped; phase229/356/357/358 guarded.

Evidence (1.19 pics/logs phase355): improvement kept
(dc unlearn1023->0, menu16->33fps), blocks remain
scene2-5.5fps, err10 session/13 stderr vs 1.18 err1,
first fault pres2244, fault top key 028ab90024cb6659
repeat94-108/104 distinct, top_n_max15360,
top_vbmin1560, disc37 tornskip25 tout28, worst CB
113 passes/1084 draws/141mb/13018 binds gpu7761ms,
good pres2463 then flat grey pres2464. Top key is
most-repeated, NOT proven faulting draw. Phase357
named next class: layout-less VB fetch / SRV lifetime.

Code hole proven: render_desc mode1 generic descriptor
for no-layout-elems draws fetches slot0 attributes at
offset i*16, stride min(elems,16)*16, ignoring guest
VB stride; fetch_oob_guard returned unguarded exactly
when no layout/elems, so a vertex span past slot0
guest bytes (1560B smallest bound VB in faulting CBs;
4 attrs stride64 = 24 verts) fetched OOB = Metal page
fault, queue stall seconds, disc/torn alternate grey.

Fix: guard mirrors generic descriptor. Attr count =
layout elem_count if set else VS vertexAttributes
(render_desc order); 0 attrs (SV_VertexID, guest
correctly no layout) = no fetch, exact prior. Else
need_v[0]=stride=ac4_metal_generic_vb_stride(attrs)
(cap16*16), slot0 capacity from guest/ring/placeholder
bytes at that stride (phase121/125 paths reused),
OOB span skips that draw only, passes kept. Counters
genericvb draws/skip in census part2c v100. Layout
draws exact prior; phase229 DontCare, 356 depthdc,
357 cbshort, 358 colordc, menu/sound/control/
all14194/wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 8 phase359 asserts;
metal_backend_apple.mm clang++ -fsyntax-only
(metal+ios shims) rc0. Storage 91,700,120,850 B
(~91.70GB/100GB) checked first, nothing deleted,
dirty tools untouched, no IPA built/packaged/
uploaded/sent, nothing pushed, derived local only.
Phone unproven: next named private test only if Hamza
asks; judge genericvb skip>0 with err/disc/tornskip
falling = fault class hit; genericvb draws=0 or skip=0
with err same = not this class, undo phase359 exactly
and isolate SRV texture lifetime next.
