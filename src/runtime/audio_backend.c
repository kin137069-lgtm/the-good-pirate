/* AC4 portable audio sink core + recording backend (phase 34).
 * See audio_backend.h for the contract. Per-voice lock-free SPSC
 * ring (producer = serialized SubmitSourceBuffer caller, consumer
 * = single render pull: AVAudioSourceNode block on Apple, caller
 * driven on host). No thread is spawned here and nothing runs
 * unless AC4_AUDIO_SINK=1 (or AC4_AUDIO_CFG_FORCE_ENABLE):
 * default OFF is inert - no allocation, no platform hook call.
 * Guest callback delivery / BuffersQueued authority stays in
 * bootshims.c; this file owns PCM, the render mix, and the
 * device-clock frame counter its tick will wait on. */
#include "audio_backend.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define AC4_AUDIO_MAX_VOICES 8
#define AC4_AUDIO_DESC_CAP 64 /* guest max queued is 4 (phase 32) */

/* Atomic helpers (__atomic builtins: host + Mach-O arm64 + the
 * tools/ios-shim headers, no <stdatomic.h> dependency). */
static uint32_t ld32(const uint32_t *p){
    return __atomic_load_n(p, __ATOMIC_ACQUIRE); }
static void st32(uint32_t *p, uint32_t v){
    __atomic_store_n(p, v, __ATOMIC_RELEASE); }
static uint64_t ld64(const uint64_t *p){
    return __atomic_load_n(p, __ATOMIC_ACQUIRE); }
static void add64(uint64_t *p, uint64_t v){
    __atomic_fetch_add(p, v, __ATOMIC_RELAXED); }
static int ldint(const int *p){ return __atomic_load_n(p, __ATOMIC_ACQUIRE); }
static void stint(int *p, int v){ __atomic_store_n(p, v, __ATOMIC_RELEASE); }
static float ldvol(const uint32_t *bits){
    uint32_t u = ld32(bits); float f; memcpy(&f, &u, 4); return f; }
static void stvol(uint32_t *bits, float f){
    if (!(f == f)) return; /* NaN: keep previous */
    if (f < 0.0f) f = 0.0f;
    if (f > 16.0f) f = 16.0f;
    uint32_t u; memcpy(&u, &f, 4); st32(bits, u); }

typedef struct { uint32_t ctx; uint32_t frames; } Ac4AudioDesc;

typedef struct {
    int used; /* create/shutdown threads only; render reads after start */
    Ac4AudioHandle handle, engine;
    Ac4WaveFormat fmt;
    uint32_t callback_va;
    float max_frequency_ratio;
    float *ring;              /* interleaved float32 stereo */
    uint32_t cap, mask;       /* cap is a power of two, in frames */
    uint32_t head, tail;      /* atomic SPSC counters (monotonic) */
    Ac4AudioDesc desc[AC4_AUDIO_DESC_CAP];
    uint32_t desc_head, desc_tail; /* atomic; producer/consumer */
    uint32_t desc_remaining;  /* consumer (render) only */
    int started, destroyed, flush_pending; /* atomic */
    uint32_t volume_bits;     /* atomic float */
    uint64_t samples_played;  /* atomic; render writes */
    /* Stored, not applied (census x0; see header). */
    float channel_volumes[2], matrix[4], frequency_ratio;
    uint32_t filter_type; float filter_frequency, filter_one_over_q;
} Ac4AudioVoice;

static struct {
    int initialized;
    Ac4AudioConfig cfg;
    int started; /* atomic */
    Ac4AudioVoice voices[AC4_AUDIO_MAX_VOICES];
    Ac4AudioHandle engines[AC4_AUDIO_MAX_VOICES];
    Ac4AudioHandle mastering[AC4_AUDIO_MAX_VOICES];
    uint32_t master_volume_bits, movie_volume_bits;
    /* atomic counters */
    uint64_t submits, submit_bytes, frames_consumed, buffer_ends;
    uint64_t underrun_events, underrun_frames, dropped_submits;
    uint64_t frames_rendered, overflow_dropped_frames;
    uint64_t clipped_frames, render_calls, flushed_buffers;
    uint64_t submit_rejected, stored_not_applied_calls, loop_unsupported;
    uint64_t frames_submitted; /* round6 ringed frames */
    uint64_t voices_created, voices_destroyed, voices_reused;
    uint64_t channel_vol_calls, matrix_calls;
    uint32_t peak_bits; /* render writes, stats reads */
} g;

/* Platform hooks live outside g: registration (Apple constructor)
 * must survive backend shutdown/re-init. */
static Ac4AudioPlatformFn g_platform_start, g_platform_stop;
static void *g_platform_ctx;

int ac4_audio_sink_enabled(void){
    const char *e = getenv("AC4_AUDIO_SINK");
    return (e && e[0] && e[0] != '0') ? 1 : 0;
}
int ac4_audio_is_apple(void){ return g_platform_start ? 1 : 0; }
void ac4_audio_sink_set_platform_hooks(Ac4AudioPlatformFn start_fn,
                                       Ac4AudioPlatformFn stop_fn,
                                       void *ctx){
    g_platform_start = start_fn; g_platform_stop = stop_fn;
    g_platform_ctx = ctx;
}

static uint32_t pow2_clamp(uint32_t v, uint32_t lo, uint32_t hi){
    uint32_t p = lo;
    while (p < v && p < hi) p <<= 1;
    return p;
}

int ac4_audio_backend_init(const Ac4AudioConfig *cfg){
    if (g.initialized) return 0;
    Ac4AudioConfig c;
    memset(&c, 0, sizeof c);
    if (cfg) c = *cfg;
    if (!ac4_audio_sink_enabled() &&
        !(c.flags & AC4_AUDIO_CFG_FORCE_ENABLE)){
        fprintf(stderr, "[audiosink] disabled (AC4_AUDIO_SINK unset)\n");
        return 1; /* not initialized: a later env/force init works */
    }
    if (!c.sample_rate) c.sample_rate = 48000;
    if (!c.channels) c.channels = 2;
    if (!c.ring_frames) c.ring_frames = 16384;
    if (!c.max_source_voices) c.max_source_voices = AC4_AUDIO_MAX_VOICES;
    if (!c.quantum_frames) c.quantum_frames = 1024;
    if (c.channels != 2 || c.sample_rate < 8000 || c.sample_rate > 192000)
        return -2;
    c.ring_frames = pow2_clamp(c.ring_frames, 1024, 262144);
    if (c.max_source_voices > AC4_AUDIO_MAX_VOICES)
        c.max_source_voices = AC4_AUDIO_MAX_VOICES;
    memset(&g, 0, sizeof g);
    g.cfg = c;
    stvol(&g.master_volume_bits, 1.0f);
    stvol(&g.movie_volume_bits, 1.0f);
    g.initialized = 1;
    fprintf(stderr, "[audiosink] init rate=%u ch=%u ring=%u quantum=%u "
            "max_voices=%u apple=%d\n", c.sample_rate, c.channels,
            c.ring_frames, c.quantum_frames, c.max_source_voices,
            ac4_audio_is_apple());
    return 0;
}

int ac4_audio_sink_stop(void){
    if (!g.initialized) return ac4_audio_sink_enabled() ? -1 : 1;
    if (!ldint(&g.started)) return 0;
    stint(&g.started, 0); /* freeze clock first; render silences */
    int rc = g_platform_stop ? g_platform_stop(g_platform_ctx) : 0;
    fprintf(stderr, "[audiosink] stop rc=%d clock=%llu\n", rc,
            (unsigned long long)ld64(&g.frames_rendered));
    return rc ? -2 : 0;
}
int ac4_audio_sink_start(void){
    if (!g.initialized) return ac4_audio_sink_enabled() ? -1 : 1;
    if (ldint(&g.started)) return 0;
    int rc = g_platform_start ? g_platform_start(g_platform_ctx) : 0;
    if (rc){
        fprintf(stderr, "[audiosink] platform start FAILED rc=%d\n", rc);
        return -2; /* clock stays frozen: guest parks, no drift */
    }
    stint(&g.started, 1);
    fprintf(stderr, "[audiosink] start clock=%llu\n",
            (unsigned long long)ld64(&g.frames_rendered));
    return 0;
}
void ac4_audio_backend_shutdown(void){
    if (!g.initialized) return;
    ac4_audio_sink_stop();
    for (int i = 0; i < AC4_AUDIO_MAX_VOICES; i++) free(g.voices[i].ring);
    memset(&g, 0, sizeof g);
}
uint64_t ac4_audio_sink_clock_frames(void){
    return g.initialized ? ld64(&g.frames_rendered) : 0;
}
void ac4_audio_sink_set_master_volume(float volume){
    stvol(&g.master_volume_bits, volume);
}
float ac4_audio_sink_master_volume(void){
    return g.initialized ? ldvol(&g.master_volume_bits) : 1.0f;
}

void ac4_audio_backend_stats(Ac4AudioStats *out){
    if (!out) return;
    memset(out, 0, sizeof *out);
    if (!g.initialized) return;
    out->submits = ld64(&g.submits);
    out->submit_bytes = ld64(&g.submit_bytes);
    out->frames_consumed = ld64(&g.frames_consumed);
    out->buffer_ends = ld64(&g.buffer_ends);
    out->underruns = ld64(&g.underrun_events);
    out->dropped_submits = ld64(&g.dropped_submits);
    out->callbacks_delivered = 0; /* bootshims.c owns delivery */
    out->frames_rendered = ld64(&g.frames_rendered);
    out->underrun_frames = ld64(&g.underrun_frames);
    out->overflow_dropped_frames = ld64(&g.overflow_dropped_frames);
    out->clipped_frames = ld64(&g.clipped_frames);
    out->render_calls = ld64(&g.render_calls);
    out->flushed_buffers = ld64(&g.flushed_buffers);
    out->submit_rejected = ld64(&g.submit_rejected);
    out->stored_not_applied_calls = ld64(&g.stored_not_applied_calls);
    out->loop_unsupported = ld64(&g.loop_unsupported);
    out->frames_submitted = ld64(&g.frames_submitted);
    out->voices_created = ld64(&g.voices_created);
    out->voices_destroyed = ld64(&g.voices_destroyed);
    out->voices_reused = ld64(&g.voices_reused);
    out->channel_vol_calls = ld64(&g.channel_vol_calls);
    out->matrix_calls = ld64(&g.matrix_calls);
    out->peak = ldvol(&g.peak_bits);
    out->enabled = 1;
    out->started = ldint(&g.started) ? 1 : 0;
    for (int i = 0; i < AC4_AUDIO_MAX_VOICES; i++){
        if (g.voices[i].used && !ldint(&g.voices[i].destroyed))
            out->live_source_voices++;
        if (g.mastering[i]) out->live_mastering_voices++;
    }
}

/* ---- engine / mastering bookkeeping ---- */
static void table_add(Ac4AudioHandle *t, Ac4AudioHandle h){
    if (!h) return;
    for (int i = 0; i < AC4_AUDIO_MAX_VOICES; i++)
        if (t[i] == h) return;
    for (int i = 0; i < AC4_AUDIO_MAX_VOICES; i++)
        if (!t[i]){ t[i] = h; return; }
}
static int table_remove(Ac4AudioHandle *t, Ac4AudioHandle h){
    for (int i = 0; i < AC4_AUDIO_MAX_VOICES; i++)
        if (t[i] == h){ t[i] = 0; return 1; }
    return 0;
}
void ac4_audio_create_engine(Ac4AudioHandle h){
    if (g.initialized) table_add(g.engines, h);
}
void ac4_audio_create_mastering(Ac4AudioHandle engine, Ac4AudioHandle voice,
                                uint32_t channels, uint32_t sample_rate){
    if (!g.initialized) return;
    table_add(g.engines, engine);
    table_add(g.mastering, voice);
    fprintf(stderr, "[audiosink] mastering voice=0x%x ch=%u rate=%u "
            "(sink rate=%u)\n", voice, channels, sample_rate,
            g.cfg.sample_rate);
}
void ac4_audio_engine_start(Ac4AudioHandle engine){
    (void)engine; ac4_audio_sink_start();
}
void ac4_audio_engine_stop(Ac4AudioHandle engine){
    (void)engine; ac4_audio_sink_stop();
}

static Ac4AudioVoice *find_voice(Ac4AudioHandle h){
    if (!h) return NULL;
    for (int i = 0; i < AC4_AUDIO_MAX_VOICES; i++)
        if (g.voices[i].used && g.voices[i].handle == h)
            return &g.voices[i];
    return NULL;
}
void ac4_audio_destroy_voice(Ac4AudioHandle voice){
    if (!g.initialized) return;
    Ac4AudioVoice *v = find_voice(voice);
    if (v){ if (!ldint(&v->destroyed)) add64(&g.voices_destroyed, 1);
            stint(&v->started, 0); stint(&v->destroyed, 1); return; }
    table_remove(g.mastering, voice);
    /* Ring/slot freed only at shutdown: render may be reading. */
}

void ac4_audio_create_source(Ac4AudioHandle engine, Ac4AudioHandle voice,
                             const Ac4WaveFormat *fmt, uint32_t flags,
                             float max_frequency_ratio,
                             uint32_t callback_va){
    (void)flags;
    if (!g.initialized || !voice || !fmt) return;
    Ac4AudioVoice *v = find_voice(voice);
    if (!v){
        /* Round15: destroyed slots are reusable (ring kept, so
         * no alloc/free race with render; destroyed voices are
         * skipped by render). Before, 8 create/destroy cycles
         * with fresh handles exhausted the table forever. */
        for (int i = 0; i < AC4_AUDIO_MAX_VOICES; i++)
            if (g.voices[i].used && ldint(&g.voices[i].destroyed)){
                v = &g.voices[i]; break; }
        if (v){
            float *ring = v->ring; uint32_t cap = v->cap;
            memset(v, 0, sizeof *v);
            v->ring = ring; v->cap = cap; v->mask = cap - 1;
            v->handle = voice; v->used = 1;
            add64(&g.voices_reused, 1);
        } else {
        uint32_t live = 0;
        for (int i = 0; i < AC4_AUDIO_MAX_VOICES; i++)
            if (g.voices[i].used && !ldint(&g.voices[i].destroyed)) live++;
        if (live >= g.cfg.max_source_voices){
            fprintf(stderr, "[audiosink] voice table full, voice=0x%x "
                    "untracked\n", voice);
            return;
        }
        for (int i = 0; i < AC4_AUDIO_MAX_VOICES; i++)
            if (!g.voices[i].used){ v = &g.voices[i]; break; }
        if (!v) return;
        memset(v, 0, sizeof *v);
        v->cap = g.cfg.ring_frames;
        v->mask = v->cap - 1;
        v->ring = (float *)calloc((size_t)v->cap * 2, sizeof(float));
        if (!v->ring){
            fprintf(stderr, "[audiosink] ring alloc FAILED voice=0x%x\n",
                    voice);
            memset(v, 0, sizeof *v);
            return;
        }
        v->handle = voice;
        v->used = 1;
        }
        add64(&g.voices_created, 1);
    } else {
        /* Re-registration of a known handle: drop queued PCM on
         * next render, keep the ring allocation. */
        stint(&v->flush_pending, 1);
        stint(&v->destroyed, 0);
    }
    v->engine = engine;
    v->fmt = *fmt;
    v->callback_va = callback_va;
    v->max_frequency_ratio = max_frequency_ratio;
    v->frequency_ratio = 1.0f;
    /* Round15 XAudio2 defaults (were memset 0: a guest
     * GetChannelVolumes/GetOutputMatrix read silence matrix). */
    v->channel_volumes[0] = v->channel_volumes[1] = 1.0f;
    v->matrix[0] = v->matrix[3] = 1.0f;
    v->matrix[1] = v->matrix[2] = 0.0f;
    v->filter_type = 0; v->filter_frequency = 1.0f;
    v->filter_one_over_q = 1.0f;
    stvol(&v->volume_bits, 1.0f);
    fprintf(stderr, "[audiosink] source voice=0x%x tag=0x%x ch=%u "
            "rate=%u bits=%u mask=0x%x callback=0x%x ring=%u\n",
            voice, fmt->format_tag, fmt->channels, fmt->sample_rate,
            fmt->bits_per_sample, fmt->channel_mask, callback_va, v->cap);
}

/* ---- submit ---- */
static int fmt_supported(const Ac4WaveFormat *f, uint32_t sink_rate){
    if (f->sample_rate != sink_rate) return 0;
    if (f->channels != 1 && f->channels != 2) return 0;
    if (f->bits_per_sample == 16)
        return f->format_tag == 1 || f->format_tag == 0xfffe;
    if (f->bits_per_sample == 32)
        return f->format_tag == 1 || f->format_tag == 3 ||
               f->format_tag == 0xfffe; /* extensible: float (proven) */
    return 0;
}
static float decode_sample(const uint8_t *p, const Ac4WaveFormat *f){
    if (f->bits_per_sample == 16){
        int16_t s; memcpy(&s, p, 2); return (float)s / 32768.0f;
    }
    if (f->format_tag == 1){ /* PCM int32 */
        int32_t s; memcpy(&s, p, 4); return (float)((double)s / 2147483648.0);
    }
    float x; memcpy(&x, p, 4); return (x == x) ? x : 0.0f; /* NaN -> 0 */
}

static int submit_core(Ac4AudioVoice *v, const Ac4WaveFormat *fmt,
                       const void *pcm, uint32_t src_frames,
                       uint32_t play_begin, uint32_t play_frames,
                       uint32_t loop_begin, uint32_t loop_length,
                       uint32_t loop_count, uint32_t ctx,
                       uint32_t stats_bytes, uint32_t *accepted_out){
    if (accepted_out) *accepted_out = 0;
    if (!fmt_supported(fmt, g.cfg.sample_rate)){
        add64(&g.submit_rejected, 1); return -2;
    }
    if (play_begin > src_frames || play_frames > src_frames - play_begin ||
        (loop_length && loop_count &&
         (loop_begin > src_frames || loop_length > src_frames - loop_begin))){
        add64(&g.submit_rejected, 1); return -4;
    }
    uint64_t total = play_frames;
    if (loop_length && loop_count){
        if (loop_count == 255){ /* infinite: first pass only, counted */
            add64(&g.loop_unsupported, 1);
        } else {
            total += (uint64_t)loop_length * loop_count;
        }
    }
    uint32_t dhead = ld32(&v->desc_head), dtail = ld32(&v->desc_tail);
    if (dhead - dtail >= AC4_AUDIO_DESC_CAP){
        add64(&g.dropped_submits, 1);
        add64(&g.submit_rejected, 1);
        return -3;
    }
    uint32_t head = ld32(&v->head), tail = ld32(&v->tail);
    uint32_t space = v->cap - (head - tail);
    uint32_t accepted = total < space ? (uint32_t)total : space;
    /* Publish the descriptor before the PCM so the consumer can
     * never pull frames it cannot account to a buffer. */
    v->desc[dhead & (AC4_AUDIO_DESC_CAP - 1)].ctx = ctx;
    v->desc[dhead & (AC4_AUDIO_DESC_CAP - 1)].frames = accepted;
    st32(&v->desc_head, dhead + 1);

    uint32_t src_frame_bytes = fmt->channels * (fmt->bits_per_sample / 8);
    int contiguous = !loop_length || !loop_count;
    if (contiguous && fmt->channels == 2 && fmt->bits_per_sample == 32 &&
        fmt->format_tag != 1 && accepted){
        /* Proven guest shape: float32 stereo, straight copy. */
        const float *src = (const float *)pcm + (size_t)play_begin * 2;
        uint32_t pos = head & v->mask;
        uint32_t first = v->cap - pos;
        if (first > accepted) first = accepted;
        memcpy(v->ring + (size_t)pos * 2, src, (size_t)first * 8);
        if (accepted > first)
            memcpy(v->ring, src + (size_t)first * 2,
                   (size_t)(accepted - first) * 8);
    } else {
        const uint8_t *base = (const uint8_t *)pcm;
        for (uint32_t i = 0; i < accepted; i++){
            uint32_t src_idx;
            if (i < play_frames) src_idx = play_begin + i;
            else src_idx = loop_begin +
                           (i - play_frames) % loop_length;
            const uint8_t *fr = base + (size_t)src_idx * src_frame_bytes;
            float l = decode_sample(fr, fmt);
            float r = fmt->channels == 2
                ? decode_sample(fr + fmt->bits_per_sample / 8, fmt) : l;
            uint32_t pos = (head + i) & v->mask;
            v->ring[(size_t)pos * 2] = l;
            v->ring[(size_t)pos * 2 + 1] = r;
        }
    }
    st32(&v->head, head + accepted); /* release PCM to consumer */
    add64(&g.submits, 1);
    add64(&g.submit_bytes, stats_bytes);
    add64(&g.frames_submitted, accepted);
    if (accepted_out) *accepted_out = accepted;
    if ((uint64_t)accepted < total){
        add64(&g.overflow_dropped_frames, total - accepted);
        add64(&g.dropped_submits, 1);
        return 1; /* partial: tail dropped, never blocks/overwrites */
    }
    return 0;
}

int ac4_audio_submit(Ac4AudioHandle voice, const Ac4AudioBuffer *buf,
                     const void *pcm_copy, size_t pcm_bytes){
    if (!g.initialized) return -1;
    if (!buf || (!pcm_copy && buf->audio_bytes)){
        add64(&g.submit_rejected, 1); return -4;
    }
    Ac4AudioVoice *v = find_voice(voice);
    if (!v || ldint(&v->destroyed)){
        add64(&g.dropped_submits, 1);
        add64(&g.submit_rejected, 1);
        return -3;
    }
    uint32_t frame_bytes = v->fmt.channels * (v->fmt.bits_per_sample / 8);
    if (!frame_bytes){ add64(&g.submit_rejected, 1); return -2; }
    uint32_t src_frames = (uint32_t)(pcm_bytes / frame_bytes);
    uint32_t play_frames = buf->play_length ? buf->play_length
        : (src_frames > buf->play_begin ? src_frames - buf->play_begin : 0);
    return submit_core(v, &v->fmt, pcm_copy, src_frames, buf->play_begin,
                       play_frames, buf->loop_begin, buf->loop_length,
                       buf->loop_count, buf->context_va,
                       buf->audio_bytes, NULL);
}

int ac4_audio_sink_submit_pcm_f32(Ac4AudioHandle voice,
                                  const float *interleaved,
                                  uint32_t frames, uint32_t context_va,
                                  uint32_t *accepted_out){
    if (!g.initialized) return -1;
    if (!interleaved && frames){
        add64(&g.submit_rejected, 1); return -4;
    }
    Ac4AudioVoice *v = find_voice(voice);
    if (!v || ldint(&v->destroyed)){
        add64(&g.dropped_submits, 1);
        add64(&g.submit_rejected, 1);
        return -3;
    }
    Ac4WaveFormat f; memset(&f, 0, sizeof f);
    f.format_tag = 3; f.channels = 2;
    f.sample_rate = g.cfg.sample_rate; f.bits_per_sample = 32;
    f.channel_mask = 3;
    return submit_core(v, &f, interleaved, frames, 0, frames, 0, 0, 0,
                       context_va, frames * 8, accepted_out);
}

void ac4_audio_voice_start(Ac4AudioHandle voice, uint32_t flags,
                           uint32_t operation_set){
    (void)flags; (void)operation_set;
    Ac4AudioVoice *v = g.initialized ? find_voice(voice) : NULL;
    if (v && !ldint(&v->destroyed)) stint(&v->started, 1);
}
void ac4_audio_voice_stop(Ac4AudioHandle voice, uint32_t flags,
                          uint32_t operation_set){
    (void)flags; (void)operation_set;
    Ac4AudioVoice *v = g.initialized ? find_voice(voice) : NULL;
    if (v) stint(&v->started, 0); /* queued PCM stays ringed */
}
void ac4_audio_flush(Ac4AudioHandle voice){
    Ac4AudioVoice *v = g.initialized ? find_voice(voice) : NULL;
    if (v) stint(&v->flush_pending, 1); /* consumer discards */
}
void ac4_audio_discontinuity(Ac4AudioHandle voice){
    (void)voice;
    if (g.initialized) add64(&g.stored_not_applied_calls, 1);
}
void ac4_audio_exit_loop(Ac4AudioHandle voice, uint32_t operation_set){
    (void)voice; (void)operation_set;
    /* Loops are expanded at submit; nothing to truncate. Census x0. */
    if (g.initialized) add64(&g.stored_not_applied_calls, 1);
}
void ac4_audio_voice_state(Ac4AudioHandle voice, uint32_t *context_va,
                           uint32_t *buffers_queued,
                           uint64_t *samples_played){
    Ac4AudioVoice *v = g.initialized ? find_voice(voice) : NULL;
    uint32_t queued = 0, ctx = 0;
    uint64_t samples = 0;
    if (v){
        uint32_t dh = ld32(&v->desc_head), dt = ld32(&v->desc_tail);
        queued = dh - dt;
        if (queued) ctx = v->desc[dt & (AC4_AUDIO_DESC_CAP - 1)].ctx;
        samples = ld64(&v->samples_played);
    }
    if (context_va) *context_va = ctx;
    if (buffers_queued) *buffers_queued = queued;
    if (samples_played) *samples_played = samples;
}

/* ---- voice parameters ---- */
void ac4_audio_set_volume(Ac4AudioHandle voice, float volume,
                          uint32_t operation_set){
    (void)operation_set;
    Ac4AudioVoice *v = g.initialized ? find_voice(voice) : NULL;
    if (v) stvol(&v->volume_bits, volume);
    else if (g.initialized){
        /* Round15: only a known mastering voice lands on the
         * master mix; an unknown/submix handle previously
         * silently re-volumed the whole game. */
        int mastering = 0;
        for (int i = 0; i < AC4_AUDIO_MAX_VOICES; i++)
            if (g.mastering[i] == voice && voice) mastering = 1;
        if (mastering) stvol(&g.master_volume_bits, volume);
        else add64(&g.stored_not_applied_calls, 1);
    }
}
void ac4_audio_set_channel_volumes(Ac4AudioHandle voice, uint32_t channels,
                                   const float *volumes,
                                   uint32_t operation_set){
    (void)operation_set;
    Ac4AudioVoice *v = g.initialized ? find_voice(voice) : NULL;
    if (v && volumes)
        for (uint32_t i = 0; i < channels && i < 2; i++)
            if (volumes[i] == volumes[i])
                v->channel_volumes[i] = volumes[i] < 0 ? 0 :
                    (volumes[i] > 16.0f ? 16.0f : volumes[i]);
    if (g.initialized) add64(&g.channel_vol_calls, 1);
}
void ac4_audio_set_output_matrix(Ac4AudioHandle voice, uint32_t src_ch,
                                 uint32_t dst_ch, const float *matrix,
                                 uint32_t operation_set){
    (void)operation_set;
    Ac4AudioVoice *v = g.initialized ? find_voice(voice) : NULL;
    if (v && matrix && src_ch == 2 && dst_ch == 2){
        for (uint32_t i = 0; i < 4; i++)
            if (matrix[i] == matrix[i])
                v->matrix[i] = matrix[i] < -16.0f ? -16.0f :
                    (matrix[i] > 16.0f ? 16.0f : matrix[i]);
    } else if (g.initialized && v)
        add64(&g.stored_not_applied_calls, 1); /* non-2x2 stored nowhere */
    if (g.initialized) add64(&g.matrix_calls, 1);
}
void ac4_audio_set_frequency_ratio(Ac4AudioHandle voice, float ratio,
                                  uint32_t operation_set){
    (void)operation_set;
    Ac4AudioVoice *v = g.initialized ? find_voice(voice) : NULL;
    if (v) v->frequency_ratio = ratio;
    if (g.initialized) add64(&g.stored_not_applied_calls, 1);
}
void ac4_audio_set_filter(Ac4AudioHandle voice, uint32_t type,
                          float frequency, float one_over_q,
                          uint32_t operation_set){
    (void)operation_set;
    Ac4AudioVoice *v = g.initialized ? find_voice(voice) : NULL;
    if (v){ v->filter_type = type; v->filter_frequency = frequency;
            v->filter_one_over_q = one_over_q; }
    if (g.initialized) add64(&g.stored_not_applied_calls, 1);
}
void ac4_audio_movie_set_volume(float volume){
    if (g.initialized) stvol(&g.movie_volume_bits, volume);
}
float ac4_audio_movie_volume(void){
    return g.initialized ? ldvol(&g.movie_volume_bits) : 1.0f; }
int ac4_audio_get_volume(Ac4AudioHandle voice,float*out){
    if (!out) return 0; *out = 1.0f;
    Ac4AudioVoice *v = g.initialized ? find_voice(voice) : NULL;
    if (v){ *out = ldvol(&v->volume_bits); return 1; }
    if (g.initialized)
        for (int i = 0; i < AC4_AUDIO_MAX_VOICES; i++)
            if (g.mastering[i] == voice && voice){
                *out = ldvol(&g.master_volume_bits); return 1; }
    return 0; }
int ac4_audio_get_channel_volumes(Ac4AudioHandle voice,uint32_t channels,float*out){
    if (!out) return 0;
    for (uint32_t i = 0; i < channels; i++) out[i] = 1.0f;
    Ac4AudioVoice *v = g.initialized ? find_voice(voice) : NULL;
    if (!v) return 0;
    for (uint32_t i = 0; i < channels && i < 2; i++)
        out[i] = v->channel_volumes[i];
    return 1; }
int ac4_audio_get_output_matrix(Ac4AudioHandle voice,uint32_t src_ch,uint32_t dst_ch,float*out){
    if (!out) return 0;
    for (uint32_t i = 0; i < src_ch * dst_ch; i++)
        out[i] = (dst_ch && (i / dst_ch) == (i % dst_ch)) ? 1.0f : 0.0f;
    Ac4AudioVoice *v = g.initialized ? find_voice(voice) : NULL;
    if (!v || src_ch != 2 || dst_ch != 2) return v ? 1 : 0;
    for (int i = 0; i < 4; i++) out[i] = v->matrix[i];
    return 1; }
int ac4_audio_get_frequency_ratio(Ac4AudioHandle voice,float*out){
    if (!out) return 0; *out = 1.0f;
    Ac4AudioVoice *v = g.initialized ? find_voice(voice) : NULL;
    if (!v) return 0; *out = v->frequency_ratio; return 1; }
int ac4_audio_get_filter(Ac4AudioHandle voice,uint32_t*type,float*frequency,float*one_over_q){
    if (type) *type = 0;
    if (frequency) *frequency = 1.0f;
    if (one_over_q) *one_over_q = 1.0f;
    Ac4AudioVoice *v = g.initialized ? find_voice(voice) : NULL;
    if (!v) return 0;
    if (type) *type = v->filter_type;
    if (frequency) *frequency = v->filter_frequency;
    if (one_over_q) *one_over_q = v->filter_one_over_q;
    return 1; }
int64_t ac4_audio_movie_clock_frames(void){
    return (int64_t)ac4_audio_sink_clock_frames();
}

/* ---- render pull (RT-safe: no lock/alloc/log/guest call) ---- */
static void desc_advance(Ac4AudioVoice *v, uint32_t pulled){
    for (;;){
        uint32_t dt = ld32(&v->desc_tail);
        if (dt == ld32(&v->desc_head)) return;
        if (!v->desc_remaining){
            v->desc_remaining =
                v->desc[dt & (AC4_AUDIO_DESC_CAP - 1)].frames;
            if (!v->desc_remaining){ /* zero-frame buffer ends now */
                st32(&v->desc_tail, dt + 1);
                add64(&g.buffer_ends, 1);
                continue;
            }
        }
        if (!pulled) return;
        uint32_t take = pulled < v->desc_remaining
            ? pulled : v->desc_remaining;
        v->desc_remaining -= take;
        pulled -= take;
        if (!v->desc_remaining){
            st32(&v->desc_tail, dt + 1);
            add64(&g.buffer_ends, 1);
        }
    }
}

static int render_core(float *left, float *right, float *inter,
                       uint32_t frames){
    if (inter) memset(inter, 0, (size_t)frames * 8);
    else { memset(left, 0, (size_t)frames * 4);
           memset(right, 0, (size_t)frames * 4); }
    if (!g.initialized || !ldint(&g.started)) return -1;
    add64(&g.render_calls, 1);
    uint32_t max_pulled = 0;
    for (int vi = 0; vi < AC4_AUDIO_MAX_VOICES; vi++){
        Ac4AudioVoice *v = &g.voices[vi];
        if (!v->used || ldint(&v->destroyed)) continue;
        if (__atomic_exchange_n(&v->flush_pending, 0, __ATOMIC_ACQ_REL)){
            uint32_t dh = ld32(&v->desc_head), dt = ld32(&v->desc_tail);
            st32(&v->tail, ld32(&v->head));
            st32(&v->desc_tail, dh);
            v->desc_remaining = 0;
            add64(&g.flushed_buffers, dh - dt);
            add64(&g.buffer_ends, dh - dt);
        }
        if (!ldint(&v->started)) continue;
        uint32_t head = ld32(&v->head), tail = ld32(&v->tail);
        uint32_t avail = head - tail;
        uint32_t pull = avail < frames ? avail : frames;
        float vol = ldvol(&v->volume_bits);
        /* Round15: channel volumes then 2x2 output matrix
         * (row-major src x dst). Defaults are 1/identity, so
         * the proven single-voice Wwise mix is unchanged. */
        float cvl = v->channel_volumes[0], cvr = v->channel_volumes[1];
        float m0 = v->matrix[0], m1 = v->matrix[1];
        float m2 = v->matrix[2], m3 = v->matrix[3];
        if (vol != 0.0f){
            for (uint32_t i = 0; i < pull; i++){
                uint32_t pos = (tail + i) & v->mask;
                float sl = v->ring[(size_t)pos * 2] * vol * cvl;
                float sr = v->ring[(size_t)pos * 2 + 1] * vol * cvr;
                float l = sl * m0 + sr * m2;
                float r = sl * m1 + sr * m3;
                if (inter){ inter[(size_t)i * 2] += l;
                            inter[(size_t)i * 2 + 1] += r; }
                else { left[i] += l; right[i] += r; }
            }
        }
        st32(&v->tail, tail + pull); /* release slots to producer */
        desc_advance(v, pull);
        add64(&g.frames_consumed, pull);
        add64(&v->samples_played, frames); /* incl. underrun silence */
        if (pull < frames){
            add64(&g.underrun_frames, frames - pull);
            add64(&g.underrun_events, 1);
        }
        if (pull > max_pulled) max_pulled = pull;
    }
    add64(&g.frames_rendered, frames); /* device clock, incl. silence */
    float master = ldvol(&g.master_volume_bits);
    float peak = ldvol(&g.peak_bits);
    uint64_t clipped = 0;
    for (uint32_t i = 0; i < frames; i++){
        float *lp = inter ? &inter[(size_t)i * 2] : &left[i];
        float *rp = inter ? &inter[(size_t)i * 2 + 1] : &right[i];
        float l = *lp * master, r = *rp * master;
        float al = l < 0 ? -l : l, ar = r < 0 ? -r : r;
        if (al > peak) peak = al;
        if (ar > peak) peak = ar;
        if (l > 1.0f || l < -1.0f || r > 1.0f || r < -1.0f) clipped++;
        *lp = l > 1.0f ? 1.0f : (l < -1.0f ? -1.0f : l);
        *rp = r > 1.0f ? 1.0f : (r < -1.0f ? -1.0f : r);
    }
    if (clipped) add64(&g.clipped_frames, clipped);
    stvol(&g.peak_bits, peak > 16.0f ? 16.0f : peak);
    return (int)max_pulled;
}
int ac4_audio_sink_render_planar(float *left, float *right, uint32_t frames){
    if (!left || !right) return -1;
    return render_core(left, right, NULL, frames);
}
int ac4_audio_sink_render_interleaved(float *out, uint32_t frames){
    if (!out) return -1;
    return render_core(NULL, NULL, out, frames);
}
