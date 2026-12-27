# phase170 local - getnameinfo string guest bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90009481180B (~90.01GB/100GB)
measured, under limit, nothing deleted. Latest was
phase169 ac53330. Dirty tools/build_fast.sh +
untracked join tools/phase101_budget.py untouched.

Proven mismatch (phase167-169 class, missed path):
getnameinfo put_str truncates host/serv numeric
strings to declared cap and guest end, but the shim
returned success, so a too-small or guest-truncated
buffer held a partial IP/port string reported whole.

Fix: ac4_metal_nameinfo_str_ok in metal_backend.h
(inlined via gok in bootshims); cap 0 = no buffer
requested, exact prior, otherwise whole string+NUL
must fit cap and guest or WSAEFAULT 10014 (same as
gethostname phase163). Normal path exact prior,
guarded systems untouched, phases 121-169 kept,
phase120 stays undone.

Host: metal_backend_test PASS incl phase170 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
