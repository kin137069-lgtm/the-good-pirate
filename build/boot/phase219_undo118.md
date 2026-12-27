# Phase219 undo of the ineffective 1.18 stack (no IPA)

Hamza verdict 2026-12-27 21:20 Africa/Casablanca: "Everything is still
the same so undo what you did. Logs on drive" — on private test 1.18
(phases118-151, delivered 04:37 UTC) vs 1.17 (~2fps torn scene,
err48 fault present3418, disc81 tout41, 640x360).

Drive check first (21:21-21:24 UTC, newest-first + name/fullText
searches + Muses folder): NO AC4 log/video/pic newer than the 1.18 IPA
itself (04:37 UTC) is visible on the connected Drive. Newest items are
hard-core-2 / bazomba files; the 18:54 log.txt is DmIOS (hard core 2),
the 21:22 crash-report.log is bazomba. So no frames to judge and no
1.18 numbers to compare — not invented. Hamza's verdict itself is the
evidence: everything still the same.

What 1.18 changed vs 1.17: 1.17 already contained phases118-120.
1.18's delta was phase121 (undo120 compute cache, placeholder VB
fetch cap, fault draw-shape log) + phases122-151 guest-bound /
fault-class guards + version bump. Local phases153-218 continued the
same guard stack, never tested. None of it fixed FPS/blocks.

Undo (red line: fix didn't fix -> undo it exactly, don't stack):
- src/ restored to phase121 commit d1b97ad, undoing all code changes
  of phases122-218 (10 files), including the 1.18 version bump
  (Info.plist back to 1.17/117; no IPA built).
- Phase121 placeholder VB fetch cap also undone exactly (header
  helper, both apple.mm call sites back to AC4_VB_UNGUARDED, its
  test asserts removed). Its own comment proved vbmiss0 in the
  1.17 run, so it never touched the faulting scene.
- Kept from phase121: undo of phase120 compute bind cache
  (dispatch0, ineffective — do not revive) and the fault
  draw-shape log (instrument only, no behaviour change).

Guarded preserved (all pre-121, untouched): launch, all-14194
building, census, disclaimer/logos normal, smooth intro, sound in,
menu/control, bundled msl, AC4LOG113, ASTC, depth format, resource
swizzles, CB-at-draw, pipeline cache/prebuild, OM/CS UAV split,
segment-commit undo, bind-plan, phase103 OOB guard, census split,
IB cache, pad trim, autostart manual-cancel, inert skip, torn-blit,
hazard ring, 640x360, save seed restore/no-overwrite, whole-game
residency (118/119).

Host proof: metal_backend_test PASS (cc gnu11, backend+format+
astc_sidecar linked), bootshims/kernel32/d3d11trace syntax-only rc0.
Storage 91,058,723,437 B (~91.06GB/100GB) before, nothing deleted,
dirty tools files untouched, derived local only, nothing pushed,
NO IPA built/packaged/uploaded/sent.

Honest blocker unchanged: faulting terrain/ocean resource behind
~2fps torn scene still unisolated; 1.18 logs not visible on Drive,
so err/disc/tout vs 1.17 unproven. Next step is logs that name the
faulting resource (fault draw-shape log kept for that), not another
guard stack.
