# phase154 local - kernel32 out/alloc guest bound - NO IPA
Local only, no IPA built/packaged/uploaded/sent;
1.18 awaiting Hamza test, do not rebuild IPA.
Storage 88872116075B (~88.87GB/100GB) at start.
Latest committed was phase152 476e181 (1.18/118
version bump on phase151). Dirty tools/build_fast.sh
+ untracked join tools untouched. A concurrent
duplicate agent had phase153 (indexed arg-array gok
span form, bootshims/d3d11trace/test) in flight in
the same tree, so this work was renumbered 154 and
its files were not raced or swept.

Proven mismatch: kernel32 unchecked out/alloc
writes. FormatMessageA ALLOCATE_BUFFER wrote the
result pointer to guest buf with no guest check
(host OOB write for truncated/huge buf);
GetLogicalDriveStringsA wrote second nul at buf+4
unchecked (put_str bounded, +4 not);
RaiseException/RtlUnwind used heap_alloc results
unchecked, so alloc failure (returns 0) wrote
record/context over low guest memory and handed
handlers rec/ctx=0, fill_context memset 0x2cc at 0.

Fix: buf span guest_ok(buf,4), drive-strings span
guest_ok(buf,5), SEH allocs require non-null
(rec/ctx/ptrs; ptrs failure skips only the filter
call, rec/ctx failure aborts loudly like existing
unhandled path). Normal path exact prior, guarded
systems untouched, phases 121-152 kept, phase120
undone, phase153 concurrent work kept separate.

Host: metal_backend_test PASS incl phase154 asserts
(and concurrent phase153 asserts present in tree),
kernel32.c syntax-only rc0. Phone FPS/frames NOT
proven, 1.17 faulting resource still unisolated,
occurrence unproven, no IPA until sure it works.
