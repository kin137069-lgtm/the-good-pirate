# phase202 local - proxy blanket argument bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works. Storage 90,354,152,948 B (~90.35GB/
100GB) checked first, under limit, nothing deleted.
Latest was phase201 943ca69. Dirty tools/build_fast.sh
+ untracked join tools/phase101_budget.py untouched.

Proven mismatch: CoSetProxyBlanket returned S_OK for
every argument, including a NULL pProxy and
auth/impersonation levels that do not exist, so the
guest believed a security blanket was set on no proxy.

Fix: ac4_metal_proxy_blanket_ok in metal_backend.h
(inlined in bootshims); success now needs a proxy, a
documented RPC_C_AUTHN_* service (or DEFAULT), a
documented RPC_C_AUTHZ_* service (or DEFAULT), authn
level 0..6 and impersonation level 0..4; anything
else fails E_INVALIDARG. Valid calls exact prior.
Guarded systems untouched, phases 121-201 kept,
phase120 undone.

Host: metal_backend_test PASS incl phase202 asserts,
bootshims.c syntax-only rc0 (gnu11). Phone FPS/frames
NOT proven, 1.17/1.18 faulting resource still
unisolated, occurrence unproven, no IPA until sure
it works.
