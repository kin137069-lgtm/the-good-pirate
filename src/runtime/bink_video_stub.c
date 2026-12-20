/* Weak portable stub: no pre-translated decoder on this
 * platform/build. The iOS strong implementation in
 * src/ios/ac4_bink_video.m overrides these at link time.
 * Returning NULL makes bootshims fill TV-range black planes
 * and log loudly instead of the old zero-plane green. */
#include "bink_video.h"
#include <stddef.h>
__attribute__((weak)) void *ac4_binkvid_open(const char *guest_path,
        uint32_t w, uint32_t h, uint32_t frames, uint32_t fps_num,
        uint32_t fps_den) {
    (void)guest_path; (void)w; (void)h; (void)frames;
    (void)fps_num; (void)fps_den;
    return NULL;
}
__attribute__((weak)) int ac4_binkvid_frame(void *ctx,
        uint32_t frame_num, uint8_t *y, int32_t y_pitch,
        uint8_t *cr, int32_t cr_pitch, uint8_t *cb, int32_t cb_pitch,
        uint32_t w, uint32_t h) {
    (void)ctx; (void)frame_num; (void)y; (void)y_pitch;
    (void)cr; (void)cr_pitch; (void)cb; (void)cb_pitch;
    (void)w; (void)h;
    return 0;
}
__attribute__((weak)) void ac4_binkvid_close(void *ctx) { (void)ctx; }
