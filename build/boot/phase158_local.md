# phase158 local - resolver/Map alloc-failure publish - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works; 1.18 test/logs pending, do not rebuild.
Storage 89266730092B (~89.27GB/100GB) at start.
Latest was phase157 00fb36b. Dirty
tools/build_fast.sh + untracked join tools untouched.

Proven mismatch (phase154/155/157 class): on heap
alloc failure (returns 0) gethostbyname cached and
published a hostent with null name/addr/list fields
the guest dereferences, cached forever; getaddrinfo
returned success with ai_addr=0, ai_addrlen=16 when
the sockaddr alloc failed; D3D11 Map wrote pData=0
with row/depth pitches and S_OK when the backing
alloc failed, so the guest wrote through null.

Fix: publish only complete structs
(ac4_metal_all_ok model in metal_backend.h, inlined
in bootshims which does not include that header);
hostent failure returns 0/WSAENOBUFS and can retry,
getaddrinfo keeps *res=0 + existing 11001 (canonname
may be null), Map zeroes the mapped struct and
returns E_OUTOFMEMORY. Normal path exact prior,
guarded systems untouched, phases 121-157 kept,
phase120 stays undone.

Host: metal_backend_test PASS incl phase158 asserts,
bootshims.c and d3d11trace.c (-Isrc/metal)
syntax-only rc0. Phone FPS/frames NOT proven, 1.17
faulting resource still unisolated, occurrence
unproven, no IPA until sure it works.
