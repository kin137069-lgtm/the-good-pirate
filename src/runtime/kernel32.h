/* AC4 iOS native port - KERNEL32 shims (phase 4B).
 *
 * Calling convention (verified against src/lifter/lift.py + build/sample.c):
 * a lifted `call dword ptr [IAT]` emits ac4_push32(return_va) then
 * ac4_call_import(c, iat_va); a tail `jmp dword ptr [IAT]` emits only
 * ac4_call_import, with the original caller's return address still on top.
 * Either way at shim entry: [esp] = return VA, [esp+4] = arg0,
 * [esp+8] = arg1, ...  Lifted guest `ret N` is `esp += 4+N; return`, i.e.
 * stdcall callee-cleanup. Every KERNEL32 import is WINAPI/stdcall, so each
 * shim below reads args at esp+4+4*n, sets eax (edx for 64-bit results
 * where Win32 does), sets eip to the return VA and advances esp by
 * 4 + 4*nargs. The caller does NOT adjust esp after the call.
 *
 * GetProcAddress returns the import's IAT slot VA itself: ac4_call_indirect
 * on that VA resolves through ac4_lookup_fn -> the same shim. The loader /
 * ac4_kernel32_init fills each IAT slot with its own VA so
 * `mov eax,[iat]; call eax` dispatches identically.
 *
 * Only names actually imported by AC4BFSP.exe (build/imports.json) are
 * declared here; gen_imports.py parses these declarations and wires those
 * imports to the shims, leaving log+abort stubs for everything else.
 * Absent from the import table (therefore NOT implemented): GlobalAlloc/
 * Free/Lock/Unlock, SetFilePointerEx, FindFirstFileW/FindNextFileW,
 * SetCurrentDirectoryW, InitializeCriticalSectionEx, GetTickCount64,
 * OutputDebugStringW, GetVersionExW, GetNativeSystemInfo, lstrcpy/lstrcat,
 * DuplicateHandle, ReleaseMutex, HeapDestroy. */
#ifndef AC4_KERNEL32_H
#define AC4_KERNEL32_H
#include "cpu.h"

/* Guest VA layout for runtime allocations (guest mem must cover it;
 * allocations fail cleanly with ERROR_NOT_ENOUGH_MEMORY if it does not):
 *   heap arena    0x10000000..0x2fffffff (HeapAlloc/LocalAlloc/cmdline)
 *   VirtualAlloc  0x30000000..0x4fffffff (page-granular reservations)
 * Image is at 0x400000, TEB/TLS at 0x7ffde000, stack above the arenas. */
#define AC4_HEAP_BASE 0x10000000u
#define AC4_HEAP_END  0x30000000u
#define AC4_VA_BASE   0x30000000u
#define AC4_VA_END    0x50000000u
#define AC4_PROCESS_HEAP 0x00ac4000u
#define AC4_IMAGE_MODULE 0x00400000u

/* game_root: read-only bundle root (guest paths resolve under it,
 * case-insensitively). save_root: writable root for created/written files;
 * NULL means "<game_root>/save" (the iOS app must pass a real writable
 * save_root explicitly). Resets all shim state; fills IAT slots. */
int  ac4_kernel32_init(Cpu*c, const char*game_root, const char*save_root);
void ac4_kernel32_shutdown(Cpu*c);
void ac4_arena_stats_dump(void);
void ac4_cs25_dump(void); /* phase25 wait/CS census, AC4_TRACE_CS25 only */
/* Phase 29 texture correlation logging (AC4_TRACE_TEXCORR, off default):
 * shared seq + FNV-1a-64 so forge reads and BC texture creates can be
 * correlated by content/buffer containment. Diagnostic only. */
int ac4_texcorr_on(void);
unsigned long long ac4_texcorr_seq(void);
uint64_t ac4_texcorr_fnv64(Cpu*c, uint32_t va, uint32_t len);
/* Read up to cap bytes from a guest path resolved like CreateFileA
 * reads (save shadow, then bundle, case-insensitive). Returns bytes
 * read or -1. Used by the Bink shim to parse real .bik headers. */
int  ac4_k32_read_bundle_file(const char*guest_path, void*buf, int cap);
/* Phase 36 guest-watch (AC4_TRACE_WATCH36, default OFF): file open/read/
 * write census with paths + forge max offsets, sampled dump to stderr.
 * Logging only; guest semantics unchanged on or off. */
int  ac4_watch36_on(void);
void ac4_watch36_file_dump(const char*tag);
/* Phase93 round6 load_ms split: cumulative guest file/wait timing
 * so the verdict separates forge streaming reads, other reads,
 * save writes, opens (case-insensitive resolve), FlushFileBuffers
 * fsync, per-handle lock wait and guest event waits from GPU /
 * pipeline / texture-upload time. Counters only; semantics exact. */
typedef struct {
    uint64_t read_calls, read_bytes, read_us, read_max_us;
    uint64_t forge_read_bytes, forge_read_us;
    uint64_t write_calls, write_bytes, write_us, write_max_us;
    uint64_t save_write_bytes;
    uint64_t open_calls, open_us, open_max_us;
    uint64_t flush_calls, flush_us;
    uint64_t lock_wait_us;
    uint64_t wait_calls, wait_us, wait_max_us, wait_polls;
    uint64_t guest_low_reads, guest_low_writes_suppressed;
    /* Round16 per-knob guest-Low reads (index = guest_low_keys
     * order: AA,Env,Tex,Shadow,Refl,GodRays,MotionBlur,SSAO,
     * VolFog,Apex) so the verdict proves Env (draw distance/
     * LOD), Refl (water) and Apex (particles) were actually
     * read at fx0, not just the total. */
    uint64_t guest_low_key_reads[10];
    /* Round11 runtime/thread/streaming census. */
    uint64_t thr_created, thr_prio_hi, thr_prio_lo;
    uint64_t cs_enter, cs_contended, cs_wait_us;
    uint64_t heap_coalesce, realloc_inplace;
    uint64_t read_hist_4k, read_hist_64k, read_hist_256k, read_hist_big;
    uint64_t forge_read_calls, pck_read_calls, pck_read_bytes;
    /* Round15 audio/DLC/save census: Wwise banks live inside
     * .pck (no loose .bnk in base package), DLC under dlc_*,
     * merged FindFirst save+game listing. Counters only. */
    uint64_t pck_opens, pck_open_fails, bnk_opens, bnk_read_bytes;
    uint64_t dlc_opens, dlc_open_fails, dlc_read_bytes;
    uint64_t sound_opens, sound_open_fails;
    uint64_t find_calls, find_save_entries, find_game_entries;
    uint64_t find_wild_dir_rejected, find_deduped;
} Ac4IoStats;
/* Round15 offline-profile persistence (Uplay achievements/save
 * metadata): append/read a small text file under save_root only,
 * parents created, append fsynced. rel is a plain relative name
 * (no drive/..); returns 1/bytes or 0/-1. Guest bundle untouched. */
int ac4_k32_save_append(const char*rel,const char*text);
int ac4_k32_save_read(const char*rel,char*buf,int cap);
/* Phase115 Uplay save files under save_root: binary read/write/
 * remove/exists for "<slot>.save" (rel validated same way). */
int ac4_k32_save_read_bin(const char*rel,void*buf,int cap,int off);
int ac4_k32_save_write_bin(const char*rel,const void*buf,int n,int off,int trunc);
int ac4_k32_save_remove_file(const char*rel);
int ac4_k32_save_file_size(const char*rel);
void ac4_k32_notify_waiters(void); /* thread-exit wake for condvar waits */
void ac4_k32_io_stats(Ac4IoStats*out);
/* Round7 RAM split: guest heap/VA arena live bytes (the
 * non-GPU remainder ram2138-gpu1446 had no guest split;
 * arena dump existed but only host harness called it). */
typedef struct { uint64_t heap_used, va_used;
                 uint64_t heap_free, va_free, heap_largest_free;
                 uint32_t heap_n, va_n, nallocs; } Ac4ArenaStats;
void ac4_arena_stats(Ac4ArenaStats*out);
/* Round22 Win32 census (USER32/GDI/registry in bootshims +
 * time/QPC/VirtualAlloc/file-path-case/locale here). Cumulative
 * counters only; verdict win22= in AC4Perf. */
typedef struct {
    uint64_t peek,peek_hit,peek_skip,dispatch,dispatch_skip,
             translate_char,post,post_bad,queue_full,
             class_reg,class_dup,win_create,win_destroy,
             defproc,adjust,spi,metrics,msgbox,gdi_dc,gdi_bad,async_key;
    uint64_t reg_open,reg_create,reg_query,reg_query_hit,
             reg_set,reg_close,reg_bad;
    uint64_t tick,qpc,qpf,timeconv_ok,timeconv_bad;
    uint64_t va_alloc,va_new_pages,va_recommit_pages,va_reserve,
             va_fail,va_bad,va_free,decommit_pages,vprotect,
             vquery_commit,vquery_reserve,vquery_free,memstatus;
    uint64_t path_ci,path_ambig,path_basename,path_trunc,path_device,
             attrs,attrs_pathnf,find_dos,trunc_nowrite,
             copy_move,copy_exists,filetime_fill;
    uint64_t locale_info,locale_bad_lcid,locale_unknown,
             cp_conv,cp_invalid,lcmap_compare;
} Ac4Win22Stats;
void ac4_win22_stats(Ac4Win22Stats*out);
/* Round24 network/platform census (WS2 offline, Steam/Uplay,
 * GFSDK/PhysX load, DInput/XInput, Bink2 in bootshims; PhysX/Apex
 * LoadLibrary + GetProcAddress strictness here). Cumulative
 * counters only; verdict net24= in AC4Perf. */
typedef struct {
    uint64_t ws_startup,ws_cleanup,ws_notinit,ws_socket_fail,
             ws_close_bad,ws_select,ws_select_timeout,ws_event,
             ws_event_bad,ws_overlapped,ws_addr_ok,ws_addr_bad,
             ws_host_local,ws_host_remote,ws_gai_local,ws_gai_remote,
             ws_gni,ws_iphlp,ws_cookie;
    uint64_t steam_init,steam_shutdown,steam_iface,steam_method,
             steam_cb_reg,steam_cb_unreg,steam_restart;
    uint64_t uplay_startup24,uplay_quit,uplay_update,uplay_event,
             uplay_singleton,uplay_bad_out;
    uint64_t gfsdk_ssao,gfsdk_shadow,gfsdk_godrays,gfsdk_gsa,
             gfsdk_out_write,gfsdk_unsupported;
    uint64_t load_physx,load_apex,load_cuda,load_other_fail,
             proc_ok,proc_miss,proc_wrong_module;
    uint64_t di_create,di_device,di_device_unknown,di_caps,
             di_prop,di_acquire,di_state,di_state_unacquired,
             di_enum,di_ref;
    uint64_t xi_state,xi_caps,xi_rumble,xi_bad_user,xi_bad_arg,
             xi_notconn;
    uint64_t bink_open24,bink_open_bad,bink_close_bad,bink_loop,
             bink_goto_clamp,bink_pause,bink_bad_handle,
             bink_no_planes,bink_bad_pitch;
} Ac4Net24Stats;
void ac4_net24_stats(Ac4Net24Stats*out);
void ac4_k32_net24_stats(Ac4Net24Stats*out); /* adds kernel32 half */
/* Round28 forge/archive + overlapped + save-slot census.
 * Guest forge hash/LZO/cache are lifted code; the host proves
 * the read path under them: exact-case resolve fast path vs
 * directory scan, overlapped EOF/partial/position semantics,
 * access/append/delete-on-close/write-through flags, byte-range
 * locks, atomic small-file copy (save slots), profile rotation.
 * Cumulative counters only; verdict io28= in AC4Perf. */
typedef struct {
    uint64_t resolve_exact,resolve_scan,resolve_miss;
    uint64_t ov_read,ov_write,ov_partial_eof,ov_eof,ov_bad;
    uint64_t ov_pos_restored,ov_no_ov_on_ov_handle;
    uint64_t read_denied,write_denied,append_write,trunc_denied;
    uint64_t dir_handle,delete_on_close,write_through,share_would_block;
    uint64_t lock_ok,lock_conflict,unlock_ok,unlock_bad,cancel_ok,cancel_bad;
    uint64_t getov_ok,getov_eof,getov_incomplete,getov_bad;
    uint64_t copy_atomic,copy_direct,copy_same,copy_fail;
    uint64_t save_rotate,find_hash_dedup,neg_seek;
} Ac4Io28Stats;
void ac4_io28_stats(Ac4Io28Stats*out);
uint64_t ac4_k32_tick_ms(void); /* shared tick/QPC/timeGetTime epoch */
uint64_t ac4_k32_qpc_us(void);

/* Implemented shims (one per imported name; see kernel32.c for semantics
 * and documented simplifications). */
void ac4_k32_GetProcessHeap(Cpu*c);
void ac4_k32_HeapCreate(Cpu*c);
void ac4_k32_HeapAlloc(Cpu*c);
void ac4_k32_HeapFree(Cpu*c);
void ac4_k32_HeapReAlloc(Cpu*c);
void ac4_k32_HeapSize(Cpu*c);
void ac4_k32_LocalAlloc(Cpu*c);
void ac4_k32_LocalFree(Cpu*c);
void ac4_k32_VirtualAlloc(Cpu*c);
void ac4_k32_VirtualFree(Cpu*c);
void ac4_k32_VirtualProtect(Cpu*c);
void ac4_k32_VirtualQuery(Cpu*c);
void ac4_k32_CreateFileA(Cpu*c);
void ac4_k32_CreateFileW(Cpu*c);
void ac4_k32_ReadFile(Cpu*c);
void ac4_k32_WriteFile(Cpu*c);
void ac4_k32_SetFilePointer(Cpu*c);
void ac4_k32_GetFileSize(Cpu*c);
void ac4_k32_GetFileSizeEx(Cpu*c);
void ac4_k32_CloseHandle(Cpu*c);
void ac4_k32_GetFileType(Cpu*c);
void ac4_k32_SetEndOfFile(Cpu*c);
void ac4_k32_FlushFileBuffers(Cpu*c);
void ac4_k32_DeleteFileA(Cpu*c);
void ac4_k32_DeleteFileW(Cpu*c);
void ac4_k32_GetFileAttributesA(Cpu*c);
void ac4_k32_GetFileAttributesW(Cpu*c);
void ac4_k32_FindFirstFileA(Cpu*c);
void ac4_k32_FindNextFileA(Cpu*c);
void ac4_k32_FindClose(Cpu*c);
void ac4_k32_CreateDirectoryA(Cpu*c);
void ac4_k32_CreateDirectoryW(Cpu*c);
void ac4_k32_GetCurrentDirectoryA(Cpu*c);
void ac4_k32_GetCurrentDirectoryW(Cpu*c);
void ac4_k32_SetCurrentDirectoryA(Cpu*c);
void ac4_k32_TlsAlloc(Cpu*c);
void ac4_k32_TlsGetValue(Cpu*c);
void ac4_k32_TlsSetValue(Cpu*c);
void ac4_k32_TlsFree(Cpu*c);
void ac4_k32_InitializeCriticalSection(Cpu*c);
void ac4_k32_InitializeCriticalSectionAndSpinCount(Cpu*c);
void ac4_k32_EnterCriticalSection(Cpu*c);
void ac4_k32_LeaveCriticalSection(Cpu*c);
void ac4_k32_TryEnterCriticalSection(Cpu*c);
void ac4_k32_DeleteCriticalSection(Cpu*c);
void ac4_k32_CreateThread(Cpu*c);
void ac4_k32_WaitForSingleObject(Cpu*c);
void ac4_k32_WaitForMultipleObjects(Cpu*c);
void ac4_k32_CreateEventA(Cpu*c);
void ac4_k32_CreateEventW(Cpu*c);
void ac4_k32_SetEvent(Cpu*c);
int ac4_k32_signal_event_handle(uint32_t h); /* round20 EnqueueSetEvent */
void ac4_k32_ResetEvent(Cpu*c);
void ac4_k32_CreateMutexW(Cpu*c);
void ac4_k32_CreateSemaphoreA(Cpu*c);
void ac4_k32_ReleaseSemaphore(Cpu*c);
void ac4_k32_GetExitCodeThread(Cpu*c);
void ac4_k32_Sleep(Cpu*c);
void ac4_k32_SleepEx(Cpu*c);
void ac4_k32_GetCurrentThreadId(Cpu*c);
void ac4_k32_GetCurrentProcessId(Cpu*c);
void ac4_k32_GetCurrentProcess(Cpu*c);
void ac4_k32_GetCurrentThread(Cpu*c);
void ac4_k32_SwitchToThread(Cpu*c);
void ac4_k32_GetTickCount(Cpu*c);
void ac4_k32_QueryPerformanceCounter(Cpu*c);
void ac4_k32_QueryPerformanceFrequency(Cpu*c);
void ac4_k32_GetSystemTimeAsFileTime(Cpu*c);
void ac4_k32_GetModuleHandleA(Cpu*c);
void ac4_k32_GetModuleHandleW(Cpu*c);
void ac4_k32_LoadLibraryA(Cpu*c);
void ac4_k32_LoadLibraryW(Cpu*c);
void ac4_k32_FreeLibrary(Cpu*c);
void ac4_k32_GetProcAddress(Cpu*c);
void ac4_k32_GetModuleFileNameA(Cpu*c);
void ac4_k32_GetModuleFileNameW(Cpu*c);
void ac4_k32_IsDebuggerPresent(Cpu*c);
void ac4_k32_GetLastError(Cpu*c);
void ac4_k32_SetLastError(Cpu*c);
void ac4_k32_OutputDebugStringA(Cpu*c);
void ac4_k32_GetVersion(Cpu*c);
void ac4_k32_GetVersionExA(Cpu*c);
void ac4_k32_GetSystemInfo(Cpu*c);
void ac4_k32_MultiByteToWideChar(Cpu*c);
void ac4_k32_WideCharToMultiByte(Cpu*c);
void ac4_k32_lstrlenA(Cpu*c);
void ac4_k32_lstrlenW(Cpu*c);
void ac4_k32_InterlockedIncrement(Cpu*c);
void ac4_k32_InterlockedDecrement(Cpu*c);
void ac4_k32_InterlockedExchange(Cpu*c);
void ac4_k32_InterlockedExchangeAdd(Cpu*c);
void ac4_k32_RaiseException(Cpu*c);
void ac4_k32_SetUnhandledExceptionFilter(Cpu*c);
void ac4_k32_GetStdHandle(Cpu*c);
void ac4_k32_ExitProcess(Cpu*c);
void ac4_k32_GetCommandLineA(Cpu*c);
void ac4_k32_GetCommandLineW(Cpu*c);
void ac4_k32_GetStartupInfoW(Cpu*c);
void ac4_k32_GetEnvironmentVariableA(Cpu*c);
void ac4_k32_GetEnvironmentVariableW(Cpu*c);
void ac4_k32_EncodePointer(Cpu*c);
void ac4_k32_DecodePointer(Cpu*c);
void ac4_k32_GetACP(Cpu*c);
void ac4_k32_GetOEMCP(Cpu*c);
void ac4_k32_IsValidCodePage(Cpu*c);

uint32_t ac4_heap_alloc(Cpu*c,uint32_t size,int zero); /* for other shim modules */
int ac4_heap_free(Cpu*c,uint32_t p);
void ac4_k32_HeapSetInformation(Cpu*c);
void ac4_k32_HeapQueryInformation(Cpu*c);
void ac4_k32_ExitThread(Cpu*c);
void ac4_k32_ResumeThread(Cpu*c);
void ac4_k32_SuspendThread(Cpu*c);
void ac4_k32_TerminateProcess(Cpu*c);
void ac4_k32_SetErrorMode(Cpu*c);
void ac4_k32_IsProcessorFeaturePresent(Cpu*c);
void ac4_k32_GetCPInfo(Cpu*c);
void ac4_k32_GetLocaleInfoA(Cpu*c);
void ac4_k32_GetLocaleInfoW(Cpu*c);
void ac4_k32_LCMapStringW(Cpu*c);
void ac4_k32_CompareStringW(Cpu*c);
void ac4_k32_GetStringTypeW(Cpu*c);
void ac4_k32_GetEnvironmentStringsW(Cpu*c);
void ac4_k32_FreeEnvironmentStringsW(Cpu*c);
void ac4_k32_ExpandEnvironmentStringsA(Cpu*c);
void ac4_k32_SetHandleCount(Cpu*c);
void ac4_k32_GetConsoleMode(Cpu*c);
void ac4_k32_SetConsoleMode(Cpu*c);
void ac4_k32_GetConsoleCP(Cpu*c);
void ac4_k32_WriteConsoleW(Cpu*c);
void ac4_k32_SetConsoleCtrlHandler(Cpu*c);
void ac4_k32_GetTimeZoneInformation(Cpu*c);
void ac4_k32_GetLocalTime(Cpu*c);
void ac4_k32_GetSystemTime(Cpu*c);
void ac4_k32_FileTimeToLocalFileTime(Cpu*c);
void ac4_k32_LocalFileTimeToFileTime(Cpu*c);
void ac4_k32_FileTimeToSystemTime(Cpu*c);
void ac4_k32_SystemTimeToFileTime(Cpu*c);
void ac4_k32_GlobalMemoryStatus(Cpu*c);
void ac4_k32_GlobalMemoryStatusEx(Cpu*c);
void ac4_k32_IsWow64Process(Cpu*c);
void ac4_k32_IsValidLocale(Cpu*c);
void ac4_k32_GetUserDefaultLCID(Cpu*c);
void ac4_k32_GetFullPathNameA(Cpu*c);
void ac4_k32_GetFullPathNameW(Cpu*c);
void ac4_k32_GetTempPathA(Cpu*c);
void ac4_k32_GetTempPathW(Cpu*c);
void ac4_k32_GetDiskFreeSpaceA(Cpu*c);
void ac4_k32_GetDiskFreeSpaceW(Cpu*c);
void ac4_k32_GetDriveTypeA(Cpu*c);
void ac4_k32_GetDriveTypeW(Cpu*c);
void ac4_k32_GetLogicalDriveStringsA(Cpu*c);
void ac4_k32_FormatMessageA(Cpu*c);
void ac4_k32_AreFileApisANSI(Cpu*c);
void ac4_k32_DebugBreak(Cpu*c);
void ac4_k32_RtlUnwind(Cpu*c);
void ac4_k32_UnhandledExceptionFilter(Cpu*c);
void ac4_k32_GetProcessAffinityMask(Cpu*c);
void ac4_k32_SetProcessAffinityMask(Cpu*c);
void ac4_k32_SetThreadAffinityMask(Cpu*c);
void ac4_k32_SetThreadPriority(Cpu*c);
void ac4_k32_SetThreadPriorityBoost(Cpu*c);
void ac4_k32_SetPriorityClass(Cpu*c);
void ac4_k32_OpenThread(Cpu*c);
void ac4_k32_WaitForMultipleObjectsEx(Cpu*c);
void ac4_k32_MoveFileA(Cpu*c);
void ac4_k32_CopyFileA(Cpu*c);
void ac4_k32_RemoveDirectoryA(Cpu*c);
void ac4_k32_SetFileAttributesA(Cpu*c);
void ac4_k32_GetFileTime(Cpu*c);
void ac4_k32_SetFileTime(Cpu*c);
void ac4_k32_GetFileInformationByHandle(Cpu*c);
void ac4_k32_FindFirstFileExA(Cpu*c);
void ac4_k32_LockFile(Cpu*c);
void ac4_k32_UnlockFile(Cpu*c);
void ac4_k32_LockFileEx(Cpu*c);
void ac4_k32_GetOverlappedResult(Cpu*c);
void ac4_k32_CancelIo(Cpu*c);
void ac4_k32_PeekNamedPipe(Cpu*c);
void ac4_k32_ReadConsoleInputA(Cpu*c);
void ac4_k32_FlushConsoleInputBuffer(Cpu*c);
void ac4_k32_SetStdHandle(Cpu*c);
void ac4_k32_EnumSystemLocalesA(Cpu*c);
void ac4_k32_SetEnvironmentVariableA(Cpu*c);
void ac4_k32_GetPrivateProfileStringW(Cpu*c);
void ac4_k32_GetPrivateProfileIntW(Cpu*c);
void ac4_k32_WritePrivateProfileStringW(Cpu*c);
void ac4_k32_GetPrivateProfileSectionNamesW(Cpu*c);
void ac4_k32_CreateProcessA(Cpu*c);
void ac4_k32_CreateProcessW(Cpu*c);
void ac4_k32_ReadFileEx(Cpu*c);
void ac4_k32_WriteFileEx(Cpu*c);
#endif
