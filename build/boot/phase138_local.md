# phase138 local - bind-array count guest bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 88,739,582,784B (~88.74GB/100GB)
at start. Latest was phase137 ae52e50 (task brief said
127; 128-137 already landed, kept). Dirty
tools/build_fast.sh + untracked join tools untouched.

Proven mismatch: replay() caps CB14/SRV64/sampler16/
UAV64/VB16, but ctx_set_cbuffers/srvs/samplers/uavs/
vertex_buffers copied the RAW guest count into the Cmd
first (VB also strides/offsets): a huge n read the guest
arrays out of bounds and allocated a huge Cmd for entries
replay could only drop; slot past cap likewise. RT/VP/
SC/RT_UAV already cap at entry (8/16/16/64 precedent).
Portable metal_backend.c never reads those arrays.

Fix: ac4_metal_bind_count(slot,n,cap) at the five
entries; in-range slot+n<=cap exact prior, tail past
the table dropped at entry, slot at/past cap = 0 as
replay already bound nothing. Guarded systems
untouched; 121-137 kept, 120 undone.

Host: metal_backend_test PASS incl phase138 asserts
(0/14/14=14, 10/2^32-1/14=4, 14/4/14=0, slot 2^32-1=0,
60/64/64=4, 15/16/16=1). Apple .mm not host-compilable
here; edits mirror existing shapes. Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no claim, no IPA until sure.
