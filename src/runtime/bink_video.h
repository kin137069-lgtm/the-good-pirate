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
/* Phase93 round6 pacing model (pure, host-tested): frame fn
 * (1-based) is due at start + (fn-1) intervals. ShouldSkip is
 * the real Bink contract the shim previously stubbed to 0:
 * when presentation falls more than one frame behind schedule
 * the guest must be told to skip decoding this frame, or a
 * slow present path stretches the movie in slow motion and it
 * never catches up to its audio/clock. */
static inline uint64_t ac4_bink_due_ms(uint64_t start_ms,
        uint32_t frame_num, uint32_t fps_num, uint32_t fps_den){
    if(!fps_num || frame_num<=1) return start_ms;
    return start_ms + (uint64_t)(frame_num-1)*1000ull*
           (fps_den?fps_den:1)/fps_num; }
static inline int ac4_bink_should_skip(uint64_t now_ms,
        uint64_t start_ms, uint32_t frame_num,
        uint32_t fps_num, uint32_t fps_den){
    if(!start_ms || !fps_num || frame_num<=1) return 0;
    uint64_t due=ac4_bink_due_ms(start_ms,frame_num,fps_num,fps_den);
    uint64_t interval=1000ull*(fps_den?fps_den:1)/fps_num;
    if(!interval) interval=1;
    return now_ms>=due+interval; }
/* Cumulative movie/save counters for the verdict (bootshims.c
 * owns them; uplay_save_* count the offline SAVE stubs, whose
 * Write persists nothing today -- counted loudly, not hidden). */
typedef struct {
    uint64_t opens, closes, doframe, decoded, black_fallback;
    uint64_t skipped, wait_notready, gotos;
    uint64_t decode_us, decode_max_us;
    uint64_t uplay_save_writes, uplay_save_reads;
    uint64_t gfsdk_calls; /* round11: generic-stub census */
    /* Round15 Bink-audio proof + Uplay offline census.
     * bink_audio_tracks = header track count summed over opens
     * (KB2 proven offset; 0 = silent movie or unknown header),
     * setvolume/soundtrack/soundsystem/openxaudio2/speaker =
     * guest wiring calls, last_volume_milli = BinkSetVolume
     * c/32768 in milliunits. No movie PCM is mixed yet -- these
     * prove what the guest asks for, not audible output. */
    uint64_t bink_audio_tracks, bink_setvolume, bink_soundtrack;
    uint64_t bink_soundsystem, bink_openxaudio2, bink_speaker_vol;
    uint64_t bink_last_volume_milli;
    /* Uplay: save_open/close/setname/remove/getsavegames,
     * ach_get/earn, isowned, startup; persisted = offline
     * profile lines appended under save_root (achievements +
     * save metadata; guest buffer format still unproven, so
     * GetAchievements/GetSavegames stay empty-list), loaded =
     * lines read back at Startup (cross-launch proof). */
    uint64_t uplay_save_open, uplay_save_close, uplay_save_setname;
    uint64_t uplay_save_remove, uplay_save_getsavegames;
    uint64_t uplay_ach_get, uplay_ach_earn, uplay_isowned;
    uint64_t uplay_startup, uplay_persisted, uplay_loaded;
    /* Phase118 save evidence that survives log trim: last
     * GetSavegames count, last Open slot/mode/ok, last Read
     * want/off/got. Session line carries them every verdict. */
    uint64_t save_last_getsavegames_count;
    uint64_t save_last_open_slot, save_last_open_mode,
             save_last_open_ok;
    uint64_t save_last_read_want, save_last_read_off,
             save_last_read_got;
} Ac4BinkStats;
void ac4_bink_stats(Ac4BinkStats *out);
#ifdef __cplusplus
}
#endif
#endif
