# Phase93 — six-hour fix round 22 (Win32 USER32/GDI/registry/time/QPC/VirtualAlloc/file-case/locale, NO IPA)
Started 2026-12-22 ~01:10 UTC. No IPA before 03:25 UTC Dec 22;
no Drive/artifact download, device unproven. Storage
98.18GB/100GB (98,182,026,120 B measured). Base round21 e9efd38.
Guarded paths untouched: sound/menu/control/all-shader build,
present bound2 + drawable pool3, clears, guest-Low values
(GlobalMemoryStatus 2GB values unchanged), archive identity,
ring, fx>=1 dispatch. Main window keeps FAKE_HWND + phase-10
activation queue; unset registry values still FILE_NOT_FOUND.
Derived data never public (census aggregates only). Untracked
tools/Join-TheGoodPirate.exe + join_parts.c left alone.

## Proven defects fixed
1. USER32 window/class state: one global wndproc (registering a
   second class hijacked dispatch), every CreateWindow returned
   the same hwnd, DestroyWindow invalidated nothing, IsWindow/
   Visible/Iconic/GetWindowRect answered for any hwnd, desktop
   IsWindow=0, Set/GetWindowLong dropped style/exstyle/id/
   userdata. Now per-class registry (duplicate register fails
   1410, unregister with windows fails 1412), per-window state
   (distinct extra hwnds, style/exstyle/instance/id/userdata/
   longs, visible/iconic, size), destroy invalidates.
2. Messages: PeekMessage only checked queue head (filtered peek
   missed later matches; hwnd=-1 thread messages never matched);
   now scans, PM_REMOVE compacts in order, MSG.time on tick
   epoch. DispatchMessage called wndproc for WM_QUIT/thread
   msgs; now skipped, dispatch goes to the window's own proc.
   TranslateMessage never made WM_CHAR; now keydown->char.
   PostMessage to bad hwnd queued+success; now fails 1400,
   broadcast -> main, queue-full counted + fails. DefWindowProc:
   WM_CLOSE destroys, ERASEBKGND/NCHITTEST/SETCURSOR answered.
   ShowWindow returns previous visibility; UpdateWindow posts
   WM_PAINT. WM_CREATE synchronous dispatch NOT added (guarded
   boot path, open list).
3. AdjustWindowRect was a no-op (frame/caption/menu expansion
   now, metrics-consistent). SystemParametersInfo zeroed pvParam
   for any action; now GETWORKAREA/NONCLIENTMETRICS/MOUSE/
   keyboard/power filled, unknown GET fails, SET accepted.
   GetSystemMetrics knew 6 indices; now frame/caption/border/
   icon/cursor/menu/scroll/minmax/virtual-origin table.
   MessageBox always IDOK (invalid for YESNO); now IDYES/
   IDRETRY/IDIGNORE/IDCONTINUE by type. EnumDisplayDevices/
   GetMonitorInfo/GetWindowPlacement respect cb/length (were
   fixed-size writes). GetAsyncKeyState: L/R shift/ctrl/alt VKs
   + low-bit pressed-since-last-call.
4. GDI: GetDC/ReleaseDC/CreateDC/DeleteDC lifetimes conflated
   (same DC, DeleteDC always success); now DC table, DeleteDC
   only created DCs, ReleaseDC validates pairing, CreateDC
   driver validated. ChoosePixelFormat validated (DC+pfd),
   SetPixelFormat once per DC + index check, ExtEscape invalid
   DC = -1. LoadImage type validated.
5. Registry: every open same handle + success, query always
   not-found, set dropped, create disposition always NEW. Now
   in-memory store: root/handle validation, ci key/value paths,
   create disposition truthful, set->query round-trip (type/
   data/MORE_DATA+required size/size-query), close invalidates
   (double close = 6), unset still FILE_NOT_FOUND + size 0.
6. Time/QPC epochs: GetTickCount start-relative vs QPC/
   timeGetTime/MSG.time absolute host monotonic (cross-clock
   deltas garbage); one epoch now (ac4_k32_tick_ms/qpc_us),
   DXGI frame-stats SyncQPC aligned. SystemTimeToFileTime
   dropped milliseconds and normalised invalid fields; now ms
   kept + range validated. FileTimeToSystemTime underflowed
   huge values and returned success on bad pointers;
   FileTimeToLocal/LocalToFile bad-pointer success fixed.
   GlobalMemoryStatusEx wrote 64B + success regardless of
   dwLength; now validated (values unchanged, guest-Low guard).
7. VirtualAlloc per-page commit bitmap: alloc-wide committed
   flag meant committing range B after A left B stale-unzeroed,
   decommit zeroed whole size unchecked, commit escaping the
   reservation memset into neighbours, invalid type/protect
   accepted, size wrap. Now first-commit zeroes per page,
   recommit preserves, MEM_RESET, escape fails 487, invalid
   type/protect fails, decommit clears+zeroes only its range.
   VirtualQuery reports contiguous same-state region (reserved
   prot = PAGE_NOACCESS, free region to next alloc). Virtual-
   Protect invalid prot/size fails.
8. File paths/case: resolve_ci took first readdir ci hit
   (nondeterministic with case-twins); exact-case wins, ci/
   ambiguity censused, basename-fallback exposure counted.
   normalize: \\?\/\\.\ prefixes, UNC server/share, drive-
   relative C:file = cwd-relative (was root), trailing dot/
   space stripping, relative AC4\ subdir no longer dropped
   (install-root drop is absolute-only), truncation counted.
   Reserved devices NUL/CON/AUX/PRN/COM1/LPT1 open as devices.
   GetFileAttributes PATH_NOT_FOUND vs FILE_NOT_FOUND. DOS
   wildcard *.* / *. semantics. CopyFile bFailIfExists ignored
   (always overwrote) and MoveFile overwrote dest + never
   deleted source; both fixed (bundle never modified/deleted).
   FindFirst/GetFileTime/GetFileInformationByHandle reported
   zero (1601) timestamps; real stat times + links/inode.
   GetFullPathName resolves ./.. + cwd; GetTempPath too-small
   returns required incl. NUL. CREATE_ALWAYS/TRUNCATE without
   write access still truncates: counted (trunc_nowrite),
   behaviour kept pending device exposure.
9. Locale/codepage: locale table wrong (SCURRENCY="1", AM/PM
   at wrong ids, SDAYNAME1=Sunday not Monday, SISO639="en-US",
   unknown type silently "en-US", LCID ignored). Now verified
   winnls table (days/months/currency/ISO/name/codepages),
   unknown type + non-en LCID fail, LOCALE_RETURN_NUMBER,
   IsValidLocale validates, EnumSystemLocales passes
   "00000409" (was "en_US"). GetCPInfo MaxCharSize UTF-8 = 4
   (was 1), invalid cp fails. MultiByte/WideChar ignored cp
   (always UTF-8: cp1252 quotes wrong, é encoded 2 bytes);
   now cp1252 table both ways, default-char/usedDefault,
   MB/WC_ERR_INVALID_CHARS honoured, overlong/surrogate UTF-8
   rejected under the flag, bounds checked. LCMap/Compare
   bounds + NULL validation.

## Census (verdict win22=, 64 fields, cumulative)
peek/hit/skip, dispatch/skip, translate_char, post/bad,
queue_full, class reg/dup, win create/destroy, defproc,
adjust, spi, metrics, msgbox, gdi dc/bad, async_key;
reg open/create/query/hit/set/close/bad; tick/qpc/qpf,
timeconv ok/bad; va alloc/new/recommit/reserve/fail/bad/free,
decommit pages, vprotect, vquery commit/reserve/free,
memstatus; path ci/ambig/basename/trunc/device, attrs/
pathnf, find_dos, trunc_nowrite, copy_move/exists,
filetime_fill; locale info/bad_lcid/unknown, cp conv/invalid,
lcmap_compare. Kernel32 half + bootshims half merged in
ac4_win22_stats; AC4Perf win22 format/args 64/64.

## Host tests
kernel32_test PASS 1065 checks (ini=1 and fx0), 975 (ini=0),
incl. ~90 round22 checks; metal_backend_test PASS;
astc_sidecar_test PASS; dxbc2msl_test.py PASS; kernel32/
bootshims/d3d11trace syntax clean; iOS-shim arm64 syntax:
bootshims/d3d11trace clean, kernel32 5 errors = HEAD baseline
(fseeko/ftello shim decls), none in round22 code. Real SDK =
CI proof.

## CI / commit
Round22 commit pushed; CI dispatched and checked once
(batched, no artifact download). Results reported to parent.

## Open list (numbered)
1. CI result round22 (real-SDK AC4Perf win22 + bootshims).
2. Device judges win22: peek_skip/queue_full, class_dup,
   post_bad, gdi_bad, reg query/hit mix, va_new vs recommit
   pages + va_bad, vquery mix, path_ci/ambig/basename,
   trunc_nowrite, locale_bad_lcid/unknown, cp_invalid.
3. Final after 03:25 UTC only: version bump, phase93
   packaging from final CI objects, IPA, verify, Drive
   replace same file, numbered test matrix.
4. Still open unproven: synchronous WM_NCCREATE/WM_CREATE,
   CREATE_ALWAYS-without-write truncation, commit-only at a
   free address (kept creating reservation, va_bad exposure),
   VirtualProtect oldp NULL (counted, kept working), registry
   persistence across launches (in-memory only), non-en-US
   locale data, MSG cursor pt, share-mode/DELETE_ON_CLOSE.
