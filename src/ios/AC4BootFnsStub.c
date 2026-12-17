/* Shell-only CI link stub (phase 28): real lifted chunks define
 * ac4_boot_fns/ac4_boot_fns_count and are linked when present
 * (AC4_HAVE_LIFTED_CHUNKS=1). Without them the shell still builds,
 * launches, shows settings/bake UI, and AC4Game refuses to boot. */
#ifndef AC4_HAVE_LIFTED_CHUNKS
#include "../runtime/runtime.h"
const Ac4FnEntry ac4_boot_fns[] = {{0, 0}};
const int ac4_boot_fns_count = 0;
#endif
