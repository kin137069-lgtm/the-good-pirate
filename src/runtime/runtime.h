/* AC4 iOS native port - runtime shim interfaces.
 * Lifted game code calls Win32/Uplay/Bink/input/audio APIs; each import is
 * replaced by a native function here (API replacement, not CPU translation). */
#ifndef AC4_RUNTIME_H
#define AC4_RUNTIME_H
#include "cpu.h"
#include <stddef.h>

/* Lifecycle */
int  ac4_runtime_init(Cpu*c, const char*game_dir);
void ac4_runtime_shutdown(Cpu*c);
Ac4Fn ac4_lookup_fn(uint32_t target_va); /* dispatch table: lifted fns + import thunks */
typedef struct { uint32_t va; Ac4Fn fn; } Ac4FnEntry;
void ac4_register_fns(const Ac4FnEntry*table,int count); /* boot/full lift table */
void ac4_register_fn_dynamic(uint32_t va,Ac4Fn fn); /* COM vtable stubs */
void ac4_trace_import(Cpu*c,const char*dll,const char*name); /* AC4_TRACE_IMPORTS=1 */
/* Unknown indirect target. Normal mode: log + census + abort (loud).
 * Discovery collect mode (AC4_COLLECT_UNKNOWN=<path>): record the VA
 * (deduped, across threads) to <path>, then park this thread forever.
 * Parking instead of faking a return keeps semantics honest: the caller
 * never proceeds past code we have not lifted, while other threads keep
 * surfacing their own unknown VAs for one batch-seeding cycle. The run
 * is bounded by timeout / Present cap from outside. */
void ac4_unknown_va(Cpu*c,uint32_t va,const char*kind);
extern int ac4_trace_on;
void ac4_r20_dump_ring(void); /* phase 20 race ring, no-op if empty */
void ac4_r21_dump_ring(void); /* phase 21 race ring, crash dump only */
void ac4_prof22_dump(void); /* phase 22 dispatch profile counters */

/* Win32 core (KERNEL32/USER32/ADVAPI32/SHELL32/OLE) - implemented per-import as needed.
 * Convention: guest args on stack (stdcall/cdecl as per import), result in eax. */
void ac4_win32_dispatch(Cpu*c, const char*dll, const char*fn);

/* Uplay loader (uplay_r1_loader.dll, 24 imports): offline stub.
 * DLC ownership (Freedom Cry, Aveline, packs) reports owned; no network. */
void ac4_uplay_dispatch(Cpu*c, const char*fn);

/* Bink video (bink2w32.dll): decode .bk2/.bik to Metal texture frames. */
typedef struct Ac4Bink Ac4Bink;
Ac4Bink* ac4_bink_open(Cpu*c, const char*path);
int  ac4_bink_next_frame(Ac4Bink*b, void*metal_texture);
void ac4_bink_close(Ac4Bink*b);

/* Input: XInput/DInput replaced by touch controls + MFi gamepad. */
typedef struct { float lx,ly,rx,ry,lt,rt; uint32_t buttons; } Ac4PadState;
void ac4_input_poll(Ac4PadState*out);

/* Audio: XAudio2 PCM sink in audio_backend.h (phase 34/35). The
 * phase-5 dead stubs ac4_audio_init/ac4_audio_submit (no callers)
 * were removed in phase 35: the stub submit signature clashed
 * with the real backend ac4_audio_submit. */

/* Files: guest paths mapped into the pre-translated data bundle (forge index). */
void* ac4_file_open(const char*guest_path, uint32_t*size_out);
#endif
