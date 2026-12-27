# phase157 local - Uplay list alloc failure - NO IPA
Local only, no IPA built/packaged/uploaded/sent until
sure it works; 1.18 test/logs pending, do not rebuild.
Storage 89166460251B (~89.17GB/100GB) at start.
Latest was phase156 9826ea7. Dirty
tools/build_fast.sh + untracked join tools untouched.
A concurrent agent had the cdkey part of this same
fix in flight in the tree; it was kept, not raced,
and completed here as one phase157.

Proven mismatch: Uplay offline {count,items} lists
(cdkeys, achievements, savegames) published on heap
alloc failure (returns 0, phase154/155 class) with
count>0 over null items/item/name, which the guest
caller dereferences; the cdkey list was also cached
incomplete forever, and achievements returned success
with a null list. Save list verdict/log also claimed
the scanned count even when nothing could publish.

Fix: publish/cache only complete lists (list struct
+ items + every item/name alloc, ac4_metal_list_ok
in metal_backend.h); failure returns 0 (savegames
publishes an empty list, verdict/log carry the
published count) so a later call can retry. Normal
path exact prior, guarded systems untouched, phases
121-156 kept, phase120 stays undone.

Host: metal_backend_test PASS incl phase157 asserts
(empty ok, non-empty needs items, null list rejected),
bootshims.c syntax-only rc0. Phone FPS/frames NOT
proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
