# phase173 local - HeapQueryInformation guest bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90010356341B (~90.01GB/100GB)
measured, under limit, nothing deleted. Latest was
phase172 0686be3. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch (required-out class, missed path):
HeapQueryInformation returned TRUE for every info
class/buffer, writing the compatibility ULONG only
when the buffer happened to fit and ignoring
ReturnLength, so a NULL/short/truncated buffer or
bad class was success with garbage left in place.

Fix: ac4_metal_heap_query_ok /
ac4_metal_heap_query_insufficient in metal_backend.h
(inlined via guest_ok in kernel32). Class 0 success
needs the 4-byte buffer (declared length >= 4) and
optional ReturnLength, when present, to fit guest,
and now writes ReturnLength=4; NULL/short buffer
with fitting ReturnLength writes 4 and fails
ERROR_INSUFFICIENT_BUFFER; other bad cases fail
ERROR_INVALID_PARAMETER. Normal path exact prior
(buffer 0, TRUE), guarded systems untouched,
phases 121-172 kept, phase120 stays undone.

Host: metal_backend_test PASS incl phase173 asserts,
kernel32.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
