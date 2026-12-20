/* Pre-translated Bink video frame source (phase 60).
 *
 * The guest renders movie frames itself: BinkGetFrameBuffersInfo
 * describes Y/cR/cB planes, the guest allocates R8 textures, maps
 * them, registers the plane pointers, and its pixel shader
 * (g_Ytex/g_cRtex/g_cBtex, proven from the DXBC RDEF) converts
 * YUV->RGB. This interface only has to supply decoded YUV420
 * planes for a frame number; bootshims.c owns the guest ABI,
 * pacing and the honest black fallback when no pre-translated
 * file exists for a movie (never green: Y=16, cR=cB=128 is
 * TV-range black through the guest shader constants).
 *
 * Pre-translated files are derived data: they live outside the
 * public repo (build/data/bink_pre/, gitignored) and are bundled
 * only into Hamza's private IPA. The portable weak stub returns
 * NULL (host harness / public shell: black fallback, loud log);
 * the iOS strong implementation (src/ios/ac4_bink_video.m)
 * decodes the bundled .mp4 with AVFoundation. */
#ifndef AC4_BINK_VIDEO_H
#define AC4_BINK_VIDEO_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Open a pre-translated frame source for a guest movie path
 * (e.g. "videos\\TWIMTBP.bik"). Returns NULL when none exists.
 * w/h/frames/fps are the real Bink header values; the source
 * must match them or refuse. */
void *ac4_binkvid_open(const char *guest_path, uint32_t w, uint32_t h,
                       uint32_t frames, uint32_t fps_num,
                       uint32_t fps_den);
/* Decode frame_num (1-based) into guest planes. Pitches are the
 * guest-registered row pitches (>= plane width). Returns 1 on
 * success, 0 when the frame is unavailable (caller fills black
 * and logs; never leaves stale/garbage planes). Sequential
 * frame numbers are the fast path; a jump re-seeks. */
int ac4_binkvid_frame(void *ctx, uint32_t frame_num,
                      uint8_t *y, int32_t y_pitch,
                      uint8_t *cr, int32_t cr_pitch,
                      uint8_t *cb, int32_t cb_pitch,
                      uint32_t w, uint32_t h);
void ac4_binkvid_close(void *ctx);
#ifdef __cplusplus
}
#endif
#endif
