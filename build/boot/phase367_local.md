# phase367 - keep passes, speed them: IB owner cache - NO IPA
Hamza 2026-12-28: "Keep the pases and speed them up", chose
keep fixing locally, no IPA yet. No pass removed/merged/skipped.

Evidence (code + 1.19 worst CB 113 passes/1084 draws/13018
binds gpu7761ms): round13 ib_cache served buffer+guest_len on
exact-handle hit, but span-cache owner still buf_of(c.ib) per
indexed draw (find_res + view recursion) whenever per-ctx
ib_res was not the bound handle, re-deriving uid/content_gen
the cache fill already resolved.

Fix: G.ib_cache_owner cached at ib_cache fill, cleared at all
four ib_cache invalidation sites (phase361 replace, shutdown,
alias repoint, release stale), span owner served zero finds on
exact handle+owner (host-tested ac4_metal_ib_owner_cached),
ring/ibr and miss paths exact prior. Counter ibown census
part2c next to srv. Identical span key/guard by construction;
phase229/356-366 + menu/sound/control/all14194/wholegame/
save/640x360 guarded.

Host metal_backend_test PASS incl 4 phase367 asserts, apple.mm
syntax rc0 via metal shim. Storage 91,717,796,658 B
(~91.72GB/100GB) checked, nothing deleted, dirty tools
untouched, no IPA/push, derived local only. Phone unproven;
judge ibown>>0 err/disc same-or-better on a named test Hamza
explicitly asks, else undo exactly. Encode CPU only.
