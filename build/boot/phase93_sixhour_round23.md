# Phase93 — six-hour fix round 23 (CRT/math/x87/SSE lifter edges, string/memory intrinsics, SEH/TLS, NO IPA)
Started 2026-12-22 ~01:19 UTC. No IPA before 03:25 UTC Dec 22;
no Drive/artifact download, device unproven. Storage
98.18GB/100GB at start. Base round22 b43eb7a.
Guarded paths untouched: sound/menu/control/all-shader build,
present bound2 + drawable pool3, clears, guest-Low values,
archive identity, ring, fx>=1 dispatch. CRT is lifted guest
code, so lifter semantics are the CRT surface. Derived data
never public (census aggregates only). Untracked
tools/Join-TheGoodPirate.exe + join_parts.c left alone.

## Proven defects fixed
1. cpu.h f80 conversions: subnormal exponent scale wrong,
   unnormal/pseudo-inf encodings silently converted as values,
   NaN sign+payload lost (host 0/0 is -NaN), repeated *=2//=2
   scaling double-rounded subnormal doubles, double->f80 lost
   NaN sign/payload and mis-normalized subnormal doubles.
   Now exact integer RNE both ways: unnormal/pseudo-NaN ->
   QNaN indefinite (sign kept), pseudo-denormal at 2^-16382,
   SNaN quieted with payload, overflow inf, subnormal-double
   ties exact.
2. Packed cvtps2dq/cvtpd2dq/cvttps2dq/cvttpd2dq used raw C
   casts: UB on NaN/overflow (ARM saturates INT_MAX, NaN->0);
   x86 indefinite 0x80000000 via scalar helpers now.
   cvtss2si/cvtsd2si route through the same indefinite path.
3. bt/bts/btr/btc memory+register offset was masked to 31
   (wrong dword for CRT bitsets index>=32); now byte address
   base+(offset>>3) sign-extended, bit offset&7. Register
   base masks to operand width (16-bit = 15, was 31).
4. div/idiv quotient overflow silently truncated (x86 #DE);
   now ac4_todo like divide-by-zero, all widths.
5. String ops were element loops; now cpu.h helpers with
   memmove/memset/memchr fast paths and byte-exact DF/overlap
   pattern replication (rep movsb esi=edi-1, DF=1 mirror),
   ECX/ESI/EDI/EFLAGS end state identical, ECX=0 scan no-op.
6. Missing lifter coverage added: loop/loope/loopne/jecxz
   (+ reachable-set following), cmovp/cmovnp, enter level 0,
   fcmovb/e/be/u/nb/ne/nbe/nu, ffree/fincstp/fdecstp,
   fnstenv/fldenv/fsave/frstor/fxsave/fxrstor (cpu.h env
   helpers, tag approximated by value), packed saturating
   add/sub + pmullw/pmulhw/pmulhuw/pmaddwd/pavgb/pavgw
   (SSE+MMX), hadd/hsub ps/pd, pshufhw/pshuflw, lddqu,
   movq2dq/movdq2q, movnti, sfence/lfence/mfence/clflush/
   pause, lock xadd/cmpxchg/add/sub/and/or/xor/inc/dec
   byte+word forms.
7. fst m32 rounded nearest always; now per x87 CW RC
   (ceil/floor/trunc one-ulp correction). ldmxcsr stored
   only; now applies RC/FTZ/DAZ to host FPCR on ARM64
   (default 0x1f80 = FPCR defaults, guarded path unchanged).
8. SEH CONTEXT offsets shifted -0x10 (edi in SegGs, ebp in
   Ebx; CRT __except_handler3 reads Ebp/Esp): now true x86
   layout incl segments, FloatSave, FXSAVE ExtendedRegisters.
   RtlUnwind NULL record now synthesizes STATUS_UNWIND +
   UNWINDING flag (__finally dereferences ExceptionFlags).
   Noncontinuable + ContinueExecution aborts loudly instead
   of resuming. Nested/Collided dispositions counted.
9. TLS: TlsAlloc/TlsFree cleared only the caller's slot, so
   freed+reallocated slots resurrected other threads' stale
   pointers; now NULL in every registered thread array
   (registry at teb_init). TlsFree(0) freed the PE template
   index and next TlsAlloc overwrote the template pointer;
   slot 0 now loader-owned, alloc starts at 1, free blocked.

## Census (verdict crt23=, 38 fields, cumulative)
f80 load/subnorm/unnorm/nan/inf/overflow/underflow/store/
store_nan; cvt_indef, fist_indef, f32_rc_round; str movs/
stos/scan/bytes/overlap/df; mxcsr load/rc_nondefault/ftz_daz;
seh raise/handler/cont_exec/cont_search/unhandled/nested/
noncont, rtl_unwind/frames/synth_rec; tls alloc/free/get/
set/bad/clear_threads/tmpl_blocked. Defined runtime.c,
incremented from cpu.h helpers + kernel32 SEH/TLS.
AC4Perf crt23 format/args 38/38.

## Host tests
cpu23_test PASS 2077 checks (f80 oracle vectors + 2000
round-trips, cvt/fist indefinite + RC modes, fst32 RC,
string DF/overlap/pattern/scan, env/FXSAVE round-trip);
lift23_test.py PASS 54 checks (capstone bytes -> generated
C semantics) + generated-C syntax clean host and arm64;
thread_seh_test PASS 30 checks (incl CONTEXT offsets, synth
record, TLS clear-all/template guard); kernel32_test PASS
1065 (ini=1) / 975 (ini=0); metal_backend_test PASS;
astc_sidecar_test PASS; dxbc2msl_test.py PASS.
iOS-shim arm64 syntax: bootshims clean, kernel32 5 errors =
round22 baseline (fseeko/ftello), runtime 4 = pthread shim
baseline, none in round23 code. Real SDK = CI proof.

## CI / commit
Round23 commit pushed; CI dispatched and checked once
(batched, no artifact download). Results reported to parent.

## Open list (numbered)
1. CI result round23 (real-SDK AC4Perf crt23 + cpu.h FPCR).
2. Device judges crt23: f80_unnorm/nan mix, cvt_indef,
   str_overlap/df/bytes, mxrc/mxftz (guest sets non-default
   MXCSR?), seh/unwind mix, tls_clear/tmpl_blocked.
3. Final after 03:25 UTC only: version bump, phase93
   packaging from final CI objects, IPA, verify, Drive
   replace same file, numbered test matrix.
4. Still open unproven: x87 precision control (PC field)
   and tag-word empty state, MXCSR exception flags/masks,
   SEH nested/collided second dispatch, RtlUnwind target_ip
   transfer, TLS expansion slots >63, bsf/bsr dest on zero
   input (architecturally undefined, kept writing 0),
   fsave/fxsave tag approximation.
