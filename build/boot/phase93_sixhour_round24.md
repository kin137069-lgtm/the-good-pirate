# Phase93 — six-hour fix round 24 (network/WS2 offline, Steam/Uplay, GFSDK/PhysX stubs, DInput/XInput, Bink2, NO IPA)
Started 2026-12-22 ~01:32 UTC. No IPA before 03:25 UTC Dec 22;
no Drive/artifact download, device unproven. Storage
98.18GB/100GB at start (98179796113 B). Base round23b b9827b1.
Guarded paths untouched: sound/menu/control/all-shader build,
present bound2 + drawable pool3, clears, guest-Low values,
archive identity, ring, fx>=1 dispatch. Derived data never
public (census aggregates only). Untracked
tools/Join-TheGoodPirate.exe + join_parts.c left alone.

## Proven defects fixed
1. WS2 offline: one global wsa_error shared by all guest
   threads (now __thread); socket ops failed WSAENETDOWN
   before WSAStartup (now WSANOTINITIALISED 10093) and
   WSACleanup had no refcount/underflow check; WSAStartup
   ignored requested version (now WSAVERNOTSUPPORTED) and
   NULL data; ordinal 11 (inet_ntoa) dispatched to inet_addr
   (ordinal 12 trace-proven inet_ntoa kept exactly, both now
   share one cached static buffer, no per-call leak);
   inet_addr accepted 999.x and lacked BSD shorthand forms
   (127.1, a.b.c, single-number) with per-part range rules;
   gethostbyname resolved ANY name to localhost and leaked a
   hostent per call (now localhost/iphone/127.0.0.1 singleton,
   remote = NULL + WSAHOST_NOT_FOUND); getaddrinfo failed
   without clearing *res (guest freeaddrinfo on garbage) and
   could not resolve localhost/numeric (now loopback addrinfo
   + sockaddr_in, service port network-order); getnameinfo
   wrote nothing (now numeric AF_INET formatting, buffers
   always cleared); gethostname truncated silently into tiny
   buffers; __WSAFDIsSet always 0 (now scans fd_set); select
   failed instantly (now empty sets sleep capped 100ms and
   return 0 with timeval zeroed, bad fd = WSAENOTSOCK);
   WSA events were one fake handle for all with Reset/Close
   always succeeding and Wait returning WAIT_FAILED (now
   distinct handles, double-close/reset-invalid fail,
   WAIT_TIMEOUT 258, waits capped 100ms); overlapped byte
   counts/flags and WSASendTo/WSARecvFrom/WSAIoctl byte
   outs left garbage (now zeroed, WSA_IO_INCOMPLETE);
   closesocket always succeeded (now WSAENOTSOCK, no socket
   ever exists offline); WSOCK32 shutdown/getsockname
   nargs/error and WSASetLastError now real.
2. IPHLPAPI/WININET: GetAdaptersAddresses returned
   ERROR_BUFFER_OVERFLOW with size 0 (guest retry loop; now
   ERROR_NO_DATA 232); GetBestInterface wrote nothing (now
   loopback dest -> index 1, else ERROR_NETWORK_UNREACHABLE);
   GetIfEntry wrote nothing (now loopback MIB_IFROW type 24);
   InternetSetCookieExA accepted NULL url/name.
3. Steam: fake COM thiscall stubs cycled method%8, returned 1
   and cleaned ZERO stack args (thiscall callee-cleanup: any
   method with args corrupted caller esp), and every
   SteamUserStats/Utils/Friends call minted a fresh object.
   Now traced 2013-SDK vtable tables (37/31/43 methods,
   correct nargs), singletons, out-params zeroed, string
   getters cached empty string, 64-bit getters zero edx,
   eax=1 shape kept. Callback register/unregister registry
   (duplicates/unknown census-visible, never invoked offline),
   Init/Shutdown state.
4. Uplay: username/email/password strings and CdKeys/
   achievements/savegames lists leaked a fresh allocation
   per call (now singletons); GetNextEvent left the event
   out-pointer garbage (now NULL, no events offline); bad
   out-pointers censused. Proven returns unchanged.
5. GFSDK: all 17 mangled SSAO/ShadowLib/Godrays imports
   dispatched to one indistinguishable generic that wrote no
   out-params. Now named entry points (imports.c +
   gen_imports.py mapping): Godrays_GetVersion writes 1.0f,
   Shadow_AddBuffer writes a deterministic buffer-id block,
   FinalizeBuffer writes *SRV=NULL (was garbage SRV to bind),
   RemoveBuffer nulls the handle; per-library census;
   MultiRes/PSM logs sampled (was every call).
6. PhysX/Apex: PhysX3/Apex/CUDA DLLs are not statically
   imported, so they land in LoadLibrary and failed with an
   unnamed sampled log. Now module named in log + census
   (load_physx/apex/cuda/other); failure stays honest (guest
   disables Apex instead of calling a fake C++ interface).
   GetProcAddress any-DLL fallback returned unrelated shims
   for wrong/NULL module (a PhysX lookup could land on a WS2
   shim); now module-strict, blocked fallbacks censused.
7. DInput: DirectInput8Create NULL ppvOut returned DI_OK;
   CreateDevice unknown GUID minted a fake device that
   EnumObjects treated as a mouse (now DIERR_DEVICENOTREG +
   *out=NULL, keyboard/mouse only); GetDeviceStatus always
   DI_OK; GetCapabilities/GetDeviceInfo/GetObjectInfo wrote
   zero/size only (now truthful caps 256 keys/3 axes+8
   buttons, device instance, object info); Get/SetProperty
   DI_OK with struct garbage (now DIPROP_RANGE -10000..10000,
   DEADZONE/SATURATION/BUFFERSIZE/AXISMODE, unsupported
   honest); Acquire/Unacquire/SetDataFormat state stored;
   AddRef/Release constant 2 (now real refcount, never
   freed); EnumDevices NULL callback E_POINTER. State still
   served unacquired (guarded poll path) but censused.
8. XInput: user index >3 and NULL state/caps/vibration
   pointers answered as normal disconnected/success-no-write
   (now 1167/ERROR_BAD_ARGUMENTS 160); GetCapabilities
   dwFlags validated (0/1); SetState user index checked
   (was rumble success for any user when pad connected);
   disconnected caps zeroed.
9. Bink2: BinkOpen NULL/empty path allocated a default movie
   and succeeded (now NULL); BIKi header trusted raw (now
   same sanity gate KB2 had); BINKLOOP flag ignored
   (NextFrame ended loop movies; now wraps + rebases clock,
   flag bit 0x00010000 census-verifiable); BinkGoto seek
   past end left FrameNum beyond the movie and silently
   unpaused (now clamped, LastFrameNum set, pause kept);
   BinkPause returned 0 always (now previous state);
   attract-open flag derived from global opens/closes totals
   (closing a logo cleared it while attract played; now
   per-movie state); double/invalid close, bad-handle
   Wait/ShouldSkip/DoFrame, no-planes DoFrame and bad
   registered pitches censused.

## Census (verdict net24=, 70 fields, cumulative)
ws startup/cleanup/notinit/socket_fail/close_bad/select/
select_timeout/event/event_bad/overlapped/addr_ok/addr_bad/
host_local/host_remote/gai_local/gai_remote/gni/iphlp/cookie;
steam init/shutdown/iface/method/cb_reg/cb_unreg/restart;
uplay startup24/quit/update/event/singleton/bad_out;
gfsdk ssao/shadow/godrays/gsa/out_write/unsupported;
load physx/apex/cuda/other_fail, proc ok/miss/wrong_module;
di create/device/device_unknown/caps/prop/acquire/state/
state_unacquired/enum/ref; xi state/caps/rumble/bad_user/
bad_arg/notconn; bink open24/open_bad/close_bad/loop/
goto_clamp/pause/bad_handle/no_planes/bad_pitch.
Defined bootshims.c + kernel32.c halves merged in
ac4_net24_stats. AC4Perf net24 format/args 70/70.

## Host tests
net24_test PASS 433 checks (WS2 lifecycle/addr/host/gai/gni/
select/events/overlapped, IPHLPAPI, Steam singleton/thiscall
esp/out-params/callbacks, Uplay singletons, GFSDK outs,
PhysX load + proc strictness, DInput create/caps/property/
refcount, XInput validation, Bink open/pause/goto/close,
census); kernel32_test PASS 1065 (ini=1) / 975 (ini=0);
input_state_test PASS; metal_backend_test PASS;
astc_sidecar_test PASS; dxbc2msl_test.py PASS.
iOS-shim arm64 syntax: bootshims clean, kernel32 fseeko/ftello
errors = round22 baseline, none in round24 code. Real SDK =
CI proof.

## CI / commit
Round24 commit pushed; CI dispatched and checked once
(batched, no artifact download). Results reported to parent.

## Open list (numbered)
1. CI result round24 (real-SDK AC4Perf net24 + bootshims).
2. Device judges net24: ws_notinit/host_remote/gai mix
   (does the guest poll network at menu?), steam_method
   (any Steam interface call at all?), load_physx/apex
   (does the guest try to load PhysX/Apex, and how often?),
   proc_wrong_module (was the fallback load-bearing?),
   di_state_unacquired, xi_bad_*, bink_loop/bad_pitch.
3. Final after 03:25 UTC only: version bump, phase93
   packaging from final CI objects, IPA, verify, Drive
   replace same file, numbered test matrix.
4. Still open unproven: BINKLOOP flag bit value, Steam
   vtable order past the imported interfaces' proven slots,
   UPLAY_SAVE_Open/Read return semantics (kept), GFSDK
   OpenDX ctx out-param shape (census only), DInput
   GetDeviceData buffered path, WS2 select/event wait caps
   vs guest timeout expectations.
