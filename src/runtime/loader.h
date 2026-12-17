/* AC4 iOS native port - PE loader + guest address space (phase 5).
 * Maps AC4BFSP.exe sections into a flat guest VA window at its fixed
 * image base 0x400000 (the PE has NO relocation directory, verified
 * phase 5: dllchars 0x8100, reloc dir empty, so no relocations are
 * needed or possible - the image must sit at 0x400000), fills the IAT
 * (incl. delay-load steam_api) with stub VAs, builds PEB/TEB/TLS/stack.
 * Guest VA layout:
 *   0x00400000 image (size_of_image 0x4e7e000)
 *   0x10000000 heap arena      (kernel32.c, commit 512MB sparse)
 *   0x30000000 VirtualAlloc    (kernel32.c, commit 512MB sparse)
 *   0x60000000 main stack 16MB, thread stacks from 0x61000000
 *   0x7f000000 per-thread TEB/TLS blocks
 *   0x7ffd0000 PEB + process parameters
 *   0x7ffde000 main TEB, 0x7ffdf000 main TLS array
 * The window is a 2GiB PROT_NONE reservation; only listed ranges are
 * committed RW (mprotect), so untouched pages cost no RAM - this is
 * what keeps the 2GB app cap plausible on device. */
#ifndef AC4_LOADER_H
#define AC4_LOADER_H
#include "cpu.h"

#define AC4_GUEST_SIZE   0x80000000u
#define AC4_STACK_BASE   0x61000000u /* top of main stack (grows down) */
#define AC4_STACK_LIMIT  0x60000000u
#define AC4_THREAD_STACK_BASE 0x61000000u
#define AC4_PEB_VA       0x7ffd0000u
#define AC4_PEB_PARAMS_VA 0x7ffd1000u

typedef struct {
    uint32_t entry_va;       /* AddressOfEntryPoint + image base */
    uint32_t image_base, size_of_image;
    uint32_t tls_index_va;   /* guest addr receiving TLS index (0 if none) */
    uint32_t tls_template_va, tls_template_size, tls_zero_fill;
    uint32_t tls_callbacks_va; /* guest VA of callback array (0 if none) */
    int      nsections, nimports, ndelay_imports, has_relocs;
} Ac4LoadedImage;

/* Reserve+commit the guest window; sets c->mem/mem_size. 0 ok. */
int ac4_guest_mem_init(Cpu*c);
/* Commit [va,va+size) RW inside the window. 0 ok. */
int ac4_guest_commit(Cpu*c, uint32_t va, uint32_t size);
/* Load PE file at host path into guest memory, fill IAT/delay IAT with
 * stub VAs, init TLS template + index. Does not set up stack/PEB. */
int ac4_load_pe(Cpu*c, const char*host_path, Ac4LoadedImage*out);
/* Build PEB + process parameters + main TEB/TLS + stack; sets esp/eip
 * ready to dispatch entry_va. cmdline is the guest command line. */
int ac4_setup_process(Cpu*c, const Ac4LoadedImage*img, const char*cmdline);
#endif
