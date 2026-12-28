# phase357 - keep passes, speed them: short-CB placeholder - NO IPA
Hamza: keep the passes and speed them up; 15min idle check
restarted (parent). No pass removed/merged/skipped.

Evidence (1.19 pics/logs phase355): improvement kept,
phase229 guarded (dc unlearn1023->0, storedc997->4,
stencil1063->0, menu16->33fps), phase356 depth-unused
DontCare guarded. Remaining: err10 session/13 stderr vs
1.18 err1, first fault pres2244, fault top key
028ab90024cb6659 repeat94-108/104 distinct, disc37
tornskip25 tout28, worst CB 113 passes/1084 draws/
141mb attach/13018 binds gpu7761ms, good pres2463 then
flat grey pres2464. Top key is most-repeated, NOT proven
faulting draw. Its shaders: VS 028ab900 cb0 Ac4CB0
float4 v[103]=1648B, PS 24cb6659 cb0 v[137]=2192B,
4 RT outputs, 4 textures. Code hole proven: bind_cb
(render) and CS CB bind checked only off+16<=buf.length,
never shader-declared CB size, so a bound CB shorter
than declared (or ring slice near segment end) makes
constant reads past buffer end = Metal page-fault class,
stalling the queue seconds per faulting CB (passes kept
but slow, discards/torn alternate presents).

Fix: parse declared CB bytes per slot from MSL
struct Ac4CB<slot>{float4 v[N]} (ac4_metal_parse_cb_bytes,
host-tested), stored on shader Res + fnv metadata cache
(restore path included, phase78 lesson). bind_cb + CS:
remaining < declared -> bind 16MB zero placeholder,
counter cbshort binds/max in census v100. Normal-size
CB exact prior (one compare/bind); unknown declared=0
exact prior. Every pass/draw kept.

Host metal_backend_test PASS incl 7 phase357 asserts.
Storage 91,699,087,944 B (~91.70GB/100GB) checked first,
nothing deleted, dirty tools untouched, no IPA built/
packaged/uploaded/sent, nothing pushed, derived local.
Phone unproven: next named private test only if Hamza
asks; judge cbshort>0 with err/disc/tornskip falling =
fault class hit; cbshort=0 with err same = this was not
the fault, undo phase357 exactly and isolate next
(layout-less VB fetch / SRV texture lifetime).
