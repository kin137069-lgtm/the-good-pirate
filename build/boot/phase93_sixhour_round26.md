# Phase93 — six-hour fix round 26b (checkpoint26, NO IPA)
Started 2026-12-22 ~01:51 UTC. No IPA before 03:25 UTC Dec 22;
only IPA on disk remains old 0.90. Storage 98.18GB/100GB at
start, no large writes this round. Base round25 607dd34.
Guarded untouched: sound/menu/control/all-shader build,
present bound2 + pool3, clears, guest-Low, archive identity
name, ring, fx>=1, verdict format. Derived never public:
commit is source/tools/workflow/docs only. Untracked
tools/Join-TheGoodPirate.exe + join_parts.c left alone.

## Log retention (partial-line / marker cap) — FIXED
1. ac4.log runtime trim never worked: g_handle was
   fileHandleForWritingAtPath (O_WRONLY) and the trim preads
   the tail -> EBADF, got<=0, no truncate. In-session ac4.log
   grew past the <256KB sendable cap (launch 128KB trim was
   the only bound). Now fileHandleForUpdatingAtPath (O_RDWR);
   marker fd likewise O_WRONLY->O_RDWR.
2. ac4-marker.log had NO runtime cap (launch trim only);
   pipeline-create markers could grow it unbounded. Now
   size-tracked, same 240KB trigger / 160KB keep, under the
   marker mutex before its fsync.
3. Partial-line: every tail trim cut at an arbitrary byte
   offset, so retained logs started mid-line (mid-UTF-8),
   e.g. a verdict fragment masquerading as a record. New
   pure-C src/ios/ac4_log_trim.h aligns the cut after the
   first newline (single-line tail kept whole); used by
   launch/session trim and runtime fd trim. Launch/session
   trim now atomic-replaces (kill mid-trim != torn log).
4. Size truth: trim returns actual new size (short pread /
   partial pwrite / EINTR handled in loops); stderr writer
   counts bytes written, not read; callers no longer assume
   exactly keep. ac4_write_file_sync write loop completed.

## Packaging script (CI verify / hash / atomic) — FIXED
tools/phase93_package.py:
- --ci-run now verified BEFORE download via gh run view:
  workflow name exact, status completed, conclusion success,
  headSha == current HEAD. Any stale/queued/failed/wrong
  run is refused (was: any id accepted).
- Downloaded objects must exactly match OBJECTS.txt (set,
  no dupes) and contain AC4BootFnsStub (excluded from link).
- IPA built+verified at temp path in same dir, fsynced,
  os.replace()d: failed zip/verify never clobbers the prior
  good IPA nor leaves a partial at the final path.
- verify_ipa exact-set: CRC testzip, no duplicate entries,
  entry set == expected 14204 names, game=0, plist exact
  version/build/bundle strings, exe non-empty + Mach-O
  magic + zip +x mode (was: count-only asserts, exe mode
  inherited from stripped file), keys 6048, seed non-empty.
- Streaming sha256 for IPA and stripped exe (was read_bytes
  of the whole IPA); bink/liblifted/tools must be non-empty.
- NEW --self-test (tempdir only, NO IPA): CI-verify accept/
  reject x4, exact-set zip good/dupe/missing/non-exec,
  atomic-replace preservation. PASS.
- 03:25 gate re-proven: --ci-run refused rc=1 at 01:53 UTC.
- Dry-run PASS: msl14194 bytes170803893 manifest sha256
  3a5ca4ad... entries14204, plist 0.91 PENDING (final step).

## CI backlog
One batched gh run list: latest success 50945209145 =
round23b b9827b1 (cumulative through round23). Round24
50946587898 and round25 50947764174 both QUEUED (macOS
queue). Their code is cumulative in round26, so after
dispatching the round26 run the two superseded queued runs
are cancelled to unblock the queue; final packaging must
still use a successful run at the final (plist-bump) commit,
now enforced by the script's headSha check. Workflow fix:
object collect fails on duplicate basenames (cp flatten
silently overwrote) and OBJECTS.txt is generated from the
source tree (ls|tee could list OBJECTS.txt itself).

## Building / archive audit — FIXED
1. Shader-build resume trusted .shader-build-progress
   alone: archive deleted/corrupt-removed + done=n progress
   (fail>0 keeps it) returned ok instantly, CS pipelines
   never rebuilt into the fresh archive. Resume now also
   requires archive file non-empty.
2. MSL-identity stale-file deletion was archSz>0-gated, so
   a missing archive left old markers/progress in place.
   Deletion now on identity change regardless.
3. bake-done / shaders-done markers were written even when
   the archive had not persisted (empty/failed serialize);
   a later partial runtime serialize made it non-empty and
   marker+archive then skipped the whole build. Markers
   now require archive non-empty after the walk (keys-done
   already did).
4. Recorded-keys countOk skip removed: .count has no keys
   identity, so count>=n skipped and marker-blessed a
   changed same/smaller-n keys set never baked. Ident-bound
   marker is the only skip proof; count stays in the log.
   Cost: one re-bake for a marker-less upgrade.
5. Recorded .keys dump now tmp+fsync+rename (was truncate-
   in-place; kill mid-dump tore the file).
Audited, unchanged by design: archive serialize writes
directly via MTLBinaryArchive (temp+rename unproven against
archive mmap/identity, device-unproven — not guessed);
serialize dirty-flag/retry semantics correct; progress
tmp+rename; recipes append partial-record ignored on load;
ident written pre-build is safe because every skip also
requires its completion marker + non-empty archive.

## Tests (host, /tmp cleaned, NO IPA)
ac4_log_trim_test PASS 8 checks (partial/aligned/no-newline/
end-newline/UTF-8/empty/NULL/CRLF; excluded from all three
Xcode targets in project.yml); phase93_package --self-test
PASS; --dry-run PASS entries14204; gate refusal rc=1;
test_package_ipa.sh 25 passed; dxbc2msl_test PASS; workflow
+ project YAML parse OK. Real-SDK compile of AC4Log.m /
AC4Game.mm / metal_backend_apple.mm changes = round26 CI
run (queued at commit time, device unproven).

## Open list (numbered)
1. Round26 CI result (real-SDK proof for this round).
2. Final after 03:25 UTC only: plist 0.90->0.91/90->91,
   commit, push, dispatch, wait success at that HEAD,
   phase93_package.py --ci-run <that id> (script now
   enforces it), verify, Drive replace same file.
3. Device judges log caps (ac4.log/marker <256KB, whole
   first line), building skips, and all round1-25 fields.
