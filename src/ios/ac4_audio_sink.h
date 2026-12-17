/* AC4 Apple audio sink (phase 34): AVAudioEngine + AVAudioSourceNode
 * pulling the portable ring in src/runtime/audio_backend.c, so
 * consumption (and the guest callback pacing derived from it) is
 * driven by the audio device clock, not a wall timer.
 *
 * Plain C header (no ObjC types) so runtime/shell code can include
 * it anywhere. The implementation (ac4_audio_sink.m) is
 * __APPLE__-guarded and registers platform start/stop hooks with
 * the portable core at load; registering touches no audio state.
 * The engine/session are created only when the portable sink is
 * started, which itself requires AC4_AUDIO_SINK=1 (default OFF):
 * linking this file changes no behaviour by itself.
 *
 * Format: 48 kHz float32 stereo, matching the proven mastering /
 * source-voice shape (tag 0xfffe ch2 rate48000 bits32). The source
 * node format is AVAudioFormat standard format (float32,
 * non-interleaved); the render block fills L/R planes directly
 * from ac4_audio_sink_render_planar(). The main mixer converts to
 * the output route format if it differs (e.g. 44.1 kHz Bluetooth)
 * - design intent, not yet device-proven. */
#ifndef AC4_AUDIO_SINK_H
#define AC4_AUDIO_SINK_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t engine_running;
    uint32_t interruptions;     /* AVAudioSession interruption began */
    uint32_t route_changes;     /* route-change notifications seen */
    uint32_t config_changes;    /* engine configuration changes */
    uint32_t restarts;          /* engine restart attempts after above */
    uint32_t start_failures;
    double session_sample_rate; /* actual, after activation; 0 if none */
    double io_buffer_duration;  /* actual, after activation; 0 if none */
} Ac4AudioSinkAppleStats;

/* Explicit registration (also done by a load-time constructor in
 * the .m; idempotent). Shell code may call this instead of relying
 * on the constructor if it prefers visible wiring. */
void ac4_audio_sink_apple_register(void);
/* Direct start/stop, bypassing the portable env gate. Prefer
 * ac4_audio_sink_start() from audio_backend.h, which is env-gated
 * and calls these through the registered hooks. 0 ok, <0 error. */
int ac4_audio_sink_apple_start(void);
int ac4_audio_sink_apple_stop(void);
void ac4_audio_sink_apple_stats(Ac4AudioSinkAppleStats *out);

#ifdef __cplusplus
}
#endif
#endif
