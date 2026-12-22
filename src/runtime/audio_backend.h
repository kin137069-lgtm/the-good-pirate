/* AC4 native audio backend (phase 31 design, phase 34 sink).
 *
 * Key decision: the lifted Wwise engine already runs (loads
 * Init.bnk from sounds_sfx.pck, render thread alive) and does all
 * event/bank/mixing/DSP work itself. The native replacement surface
 * is therefore ONLY the XAudio2.7 PCM sink it submits to, plus the
 * Bink movie-audio path - NOT a Wwise reimplementation. Guest COM
 * objects are keyed by guest VA, mirroring metal_backend.h.
 *
 * Proven guest shape (phases 32-33, see AUDIO_DESIGN.md): one
 * source voice, fmt tag 0xfffe ch2 rate48000 bits32 mask0x3
 * (IEEE-float subformat), mastering 48000 Hz. With the existing
 * env-gated AC4_AUDIO_CALLBACK=1 (default OFF) in bootshims.c,
 * OnVoiceProcessingPassStart submits 1024-frame / 8192 B buffers
 * (cap-6000: submit=14068, nonzero=9770, peak=0.2124). That
 * callback thread is paced by a host wall clock today, which
 * underruns against host speed (1737 quanta cap-6000); it must
 * not ship as the device clock.
 *
 * Phase 34 implements the sink that replaces that pacing:
 *   audio_backend.c        portable core + recording backend.
 *                          Per-voice lock-free SPSC ring of
 *                          interleaved float32 stereo @ sink rate,
 *                          PCM copied/converted at submit, render
 *                          mix pulls frames and advances the sink
 *                          clock. On the host the pull is driven
 *                          by the caller (unit test / future
 *                          virtual-clock tick); no thread, no
 *                          sound, nothing runs unless enabled.
 *   src/ios/ac4_audio_sink.m
 *                          Apple only (__APPLE__-guarded):
 *                          AVAudioEngine + AVAudioSourceNode whose
 *                          render block pulls the same ring, so
 *                          consumption - and therefore the clock
 *                          the guest callback thread waits on -
 *                          is driven by the audio device, not a
 *                          timer. AVAudioSession category/rate,
 *                          interruption + route-change skeleton.
 *                          Registers platform start/stop hooks
 *                          with the portable core; creating the
 *                          file/engine happens only on sink start.
 *
 * Env gates, both default OFF:
 *   AC4_AUDIO_CALLBACK=1  existing bootshims callback delivery.
 *   AC4_AUDIO_SINK=1      this backend: init/start/submit/render
 *                         do real work. Unset/0 = init reports
 *                         disabled, submit/render are inert
 *                         (silence), no engine, no session, no
 *                         allocation. AC4_AUDIO_CFG_FORCE_ENABLE
 *                         is the explicit programmatic opt-in
 *                         (unit test, future shell setting).
 * Phase 35 wired bootshims.c to this backend behind BOTH gates
 * (see build/boot/phase35_audio.md): mastering/source register,
 * SubmitSourceBuffer copies PCM into the ring, Start/Stop/Flush/
 * SetVolume/engine forward, Apple tick waits on the sink clock,
 * host tick pulls one quantum (recording). Either gate off =
 * no backend call at all, guest behaviour unchanged (guard
 * cap-6000 proven).
 *
 * Threading contract:
 *  - Submit/start/stop/volume may arrive on any guest thread, but
 *    submits to ONE voice must be serialized by the caller (SPSC
 *    ring: one producer per voice, which is the proven Wwise
 *    shape - submits happen on the single callback thread).
 *  - The render pull (CoreAudio RT thread / host caller) NEVER
 *    calls guest code, never blocks, never allocates or logs: it
 *    only reads the rings, mixes, and bumps atomic counters.
 *  - Guest IXAudio2VoiceCallback delivery stays in bootshims.c;
 *    on Apple its tick waits for ac4_audio_sink_clock_frames()
 *    to cross the next quantum boundary instead of sleeping on
 *    a wall deadline (wiring proposal in phase34_audio.md).
 *    Buffer-end/BuffersQueued guest accounting likewise stays
 *    there; this backend's descriptor queue is a sink-side
 *    observation (voice_state/buffer_ends) that must agree with
 *    it within one quantum, not a second guest authority.
 *  - Init/shutdown/create/destroy are not concurrent with
 *    render; stop the sink before shutdown.
 */
#ifndef AC4_AUDIO_BACKEND_H
#define AC4_AUDIO_BACKEND_H
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef uint32_t Ac4AudioHandle; /* guest VA of COM object, 0 = null */

/* WAVEFORMATEX shape the guest passes to CreateSourceVoice.
 * Proven contents (phase 32): tag 0xfffe ch2 rate48000 bits32
 * mask0x3, SubFormat GUID head 0x00000003 (IEEE float). */
typedef struct {
    uint16_t format_tag;   /* 1=PCM, 3=float, 0xfffe=extensible */
    uint16_t channels;
    uint32_t sample_rate;
    uint16_t bits_per_sample;
    uint32_t channel_mask; /* extensible only, else 0 */
} Ac4WaveFormat;

/* XAUDIO2_BUFFER shape (36B guest struct), decoded at submit. */
typedef struct {
    uint32_t flags;        /* XAUDIO2_END_OF_STREAM=0x40 */
    uint32_t audio_bytes;
    uint32_t audio_data_va;/* guest VA; backend copies at submit */
    uint32_t play_begin, play_length;   /* in samples, 0 length = all */
    uint32_t loop_begin, loop_length, loop_count; /* 255 = infinite */
    uint32_t context_va;   /* echoed back in OnBufferEnd/GetState */
} Ac4AudioBuffer;

#define AC4_AUDIO_CFG_FORCE_ENABLE 0x1u /* bypass AC4_AUDIO_SINK gate */
typedef struct {
    uint32_t sample_rate;      /* sink rate; 0 = 48000 (mastering) */
    uint32_t channels;         /* must be 2 (stereo mastering); 0 = 2 */
    uint32_t ring_frames;      /* per-voice ring; 0 = 16384, pow2 */
    uint32_t max_source_voices;/* 0 = 8, clamped to 8 */
    uint32_t flags;            /* AC4_AUDIO_CFG_* */
    uint32_t quantum_frames;   /* guest quantum; 0 = 1024 */
} Ac4AudioConfig;

typedef struct {
    uint64_t submits, submit_bytes, frames_consumed, buffer_ends;
    uint64_t underruns, dropped_submits, callbacks_delivered;
    uint32_t live_source_voices, live_mastering_voices;
    /* phase 34 sink counters (appended; fields above keep order).
     * frames_rendered = device-clock frames incl. underrun
     * silence, advances only while the sink is started.
     * frames_consumed = frames actually pulled from voice rings.
     * underruns (above) = underrun events; underrun_frames is
     * the frame total. peak = rendered peak pre-clamp. */
    uint64_t frames_rendered, underrun_frames;
    uint64_t overflow_dropped_frames, clipped_frames, render_calls;
    uint64_t flushed_buffers, submit_rejected;
    uint64_t stored_not_applied_calls, loop_unsupported;
    float peak;
    uint32_t enabled, started;
    /* Phase93 round6: frames actually ringed at submit.
     * Ring occupancy = frames_submitted - frames_consumed
     * (minus flushed); the old verdict drift formula
     * rendered-consumed-underrun is identically ~0 for one
     * voice and proved nothing. Queue ms judges starvation. */
    uint64_t frames_submitted;
    /* Round15 voice census: created/destroyed/reused slots,
     * channel-volume + matrix applications in the render mix. */
    uint64_t voices_created, voices_destroyed, voices_reused;
    uint64_t channel_vol_calls, matrix_calls;
} Ac4AudioStats;

/* 0 = enabled, 1 = disabled by env gate (inert), <0 = error.
 * Idempotent while initialized; cfg NULL = defaults. */
int  ac4_audio_backend_init(const Ac4AudioConfig *cfg);
void ac4_audio_backend_shutdown(void);
int  ac4_audio_is_apple(void); /* 1 platform hooks registered (Apple) */
void ac4_audio_backend_stats(Ac4AudioStats *out);
int  ac4_audio_sink_enabled(void); /* AC4_AUDIO_SINK env, default 0 */

/* Sink start/stop. Start calls the registered platform hook
 * (Apple: AVAudioSession + AVAudioEngine start); with no hook it
 * is the recording backend and render pulls are caller-driven.
 * 0 ok, 1 disabled by env gate (hook NOT called), <0 error.
 * Idempotent. Stop freezes the sink clock and keeps queued PCM. */
int  ac4_audio_sink_start(void);
int  ac4_audio_sink_stop(void);
/* Device-clock frames rendered since init (incl. silence).
 * The guest callback tick waits on this crossing quantum
 * boundaries; it does not advance while stopped/disabled. */
uint64_t ac4_audio_sink_clock_frames(void);
void ac4_audio_sink_set_master_volume(float volume); /* render mix */
float ac4_audio_sink_master_volume(void);

/* Platform hooks (Apple sink registers these; portable core
 * owns all ring/render/stats logic). start/stop run on a
 * non-RT thread and return 0 on success. */
typedef int (*Ac4AudioPlatformFn)(void *ctx);
void ac4_audio_sink_set_platform_hooks(Ac4AudioPlatformFn start_fn,
                                       Ac4AudioPlatformFn stop_fn,
                                       void *ctx);

/* Render pull: mix every started voice (per-voice volume, then
 * master volume, final clamp to [-1,1] counted in stats) into
 * silence where a ring is short (underrun counted per started
 * voice). RT-safe: no lock/alloc/log/guest call. Returns frames
 * that carried voice data (max pulled from any one voice),
 * 0 = pure silence/underrun, -1 = sink not started/disabled
 * (output still silenced, clock does not advance). */
int ac4_audio_sink_render_planar(float *left, float *right,
                                 uint32_t frames);
int ac4_audio_sink_render_interleaved(float *out, uint32_t frames);

/* Convenience submit of interleaved float32 stereo at sink rate
 * (unit test, future movie PCM). accepted_out (nullable) gets
 * frames actually ringed; the rest is overflow-dropped. Same
 * return codes as ac4_audio_submit. */
int ac4_audio_sink_submit_pcm_f32(Ac4AudioHandle voice,
                                  const float *interleaved,
                                  uint32_t frames, uint32_t context_va,
                                  uint32_t *accepted_out);

/* Engine / mastering voice (IXAudio2 + IXAudio2MasteringVoice).
 * Census: 2 engines created (Wwise + one mastering-only, presumed
 * Bink's - unproven), Initialize(0,-1), CreateMasteringVoice
 * (channels 0=default, rate 48000 then 0), GetDeviceDetails x2.
 * engine_start/stop map to sink start/stop. */
void ac4_audio_create_engine(Ac4AudioHandle h);
void ac4_audio_create_mastering(Ac4AudioHandle engine, Ac4AudioHandle voice,
                                uint32_t channels, uint32_t sample_rate);
void ac4_audio_engine_start(Ac4AudioHandle engine);
void ac4_audio_engine_stop(Ac4AudioHandle engine);
void ac4_audio_destroy_voice(Ac4AudioHandle voice); /* any voice kind */

/* Source voice (IXAudio2SourceVoice). Census: exactly 1 created,
 * SetVolume(1.0), Start(0,0), then (callbacks on) 14068 submits
 * of 8192 B. callback_va = guest IXAudio2VoiceCallback object;
 * delivery itself stays in bootshims.c (see header contract).
 * Submit copies/converts PCM into the voice ring at submit time
 * (guest buffer lifetime ends at OnBufferEnd): float32/int32/
 * int16, mono duplicated to stereo, rate must equal sink rate
 * (no resampler - a mismatch is rejected and counted, never
 * silently pitch-shifted). Finite loops are expanded into the
 * ring; infinite loops ring the first pass only and count
 * loop_unsupported (guest loop census is x0 today).
 * Returns 0 = all frames ringed, 1 = partial (overflow tail
 * dropped + counted, never blocks, never overwrites unread
 * PCM), -1 disabled/uninitialized, -2 format/rate mismatch,
 * -3 unknown/destroyed voice or descriptor queue full,
 * -4 bad arguments. The caller keeps the guest HRESULT success
 * regardless; a drop is a sink-side counted event. */
void ac4_audio_create_source(Ac4AudioHandle engine, Ac4AudioHandle voice,
                             const Ac4WaveFormat *fmt, uint32_t flags,
                             float max_frequency_ratio,
                             uint32_t callback_va);
int  ac4_audio_submit(Ac4AudioHandle voice, const Ac4AudioBuffer *buf,
                      const void *pcm_copy, size_t pcm_bytes);
void ac4_audio_voice_start(Ac4AudioHandle voice, uint32_t flags,
                           uint32_t operation_set);
void ac4_audio_voice_stop(Ac4AudioHandle voice, uint32_t flags,
                          uint32_t operation_set);
/* Flush discards ringed PCM + descriptors on the next render
 * pull (consumer-side, SPSC-safe); guest OnBufferEnd delivery
 * for flushed buffers stays with bootshims.c. */
void ac4_audio_flush(Ac4AudioHandle voice);
void ac4_audio_discontinuity(Ac4AudioHandle voice);
void ac4_audio_exit_loop(Ac4AudioHandle voice, uint32_t operation_set);
/* XAUDIO2_VOICE_STATE out: current context, queued, samples played
 * (samples = frames rendered while the voice was started, incl.
 * underrun silence - same definition as phase 33). Sink-side
 * observation; bootshims.c remains the guest authority. */
void ac4_audio_voice_state(Ac4AudioHandle voice, uint32_t *context_va,
                           uint32_t *buffers_queued,
                           uint64_t *samples_played);

/* Voice parameters. Census: only SetVolume(1.0) seen. Volume is
 * applied in the render mix (queued PCM included, XAudio2
 * shape). Round15: channel volumes (L/R) and a 2x2 output
 * matrix are applied in the render mix too (defaults 1/identity,
 * census x0, so the proven Wwise path is bit-identical);
 * filter / frequency ratio stay stored+counted (no resampler/
 * biquad guessed) with truthful getters. */
void ac4_audio_set_volume(Ac4AudioHandle voice, float volume,
                          uint32_t operation_set);
void ac4_audio_set_channel_volumes(Ac4AudioHandle voice, uint32_t channels,
                                   const float *volumes,
                                   uint32_t operation_set);
void ac4_audio_set_output_matrix(Ac4AudioHandle voice, uint32_t src_ch,
                                 uint32_t dst_ch, const float *matrix,
                                 uint32_t operation_set);
void ac4_audio_set_frequency_ratio(Ac4AudioHandle voice, float ratio,
                                  uint32_t operation_set);
/* filter: type 0=lowpass 1=bandpass 2=highpass (XAUDIO2_FILTER_TYPE),
 * frequency in XAudio2 normalized units, one_over_q. */
void ac4_audio_set_filter(Ac4AudioHandle voice, uint32_t type,
                          float frequency, float one_over_q,
                          uint32_t operation_set);
/* Round15 truthful getters (guest GetVolume/GetChannelVolumes/
 * GetOutputMatrix/GetFrequencyRatio/GetFilterParameters were
 * zeroed or hard-coded 1.0 regardless of prior sets). Return 1
 * when the voice is known (out filled), 0 unknown (out gets
 * XAudio2 defaults: volume/ratio 1, channels 1, identity). */
int ac4_audio_get_volume(Ac4AudioHandle voice,float*out);
int ac4_audio_get_channel_volumes(Ac4AudioHandle voice,uint32_t channels,float*out);
int ac4_audio_get_output_matrix(Ac4AudioHandle voice,uint32_t src_ch,uint32_t dst_ch,float*out);
int ac4_audio_get_frequency_ratio(Ac4AudioHandle voice,float*out);
int ac4_audio_get_filter(Ac4AudioHandle voice,uint32_t*type,float*frequency,float*one_over_q);
float ac4_audio_movie_volume(void);

/* Bink movie audio. Census: Bink shim decodes nothing today.
 * Design choice in AUDIO_DESIGN.md: offline-transcode .bik/.bk2
 * to iOS-native (HEVC+AAC) and drive Bink frame semantics from
 * the player clock. Movie volume is stored; the movie clock is
 * the sink clock. No movie PCM is mixed yet. */
void ac4_audio_movie_set_volume(float volume); /* 0..1, Bink track mix */
int64_t ac4_audio_movie_clock_frames(void);    /* consumed @ sink rate */

#ifdef __cplusplus
}
#endif
#endif
