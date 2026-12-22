/* Host test for phase 34 audio sink core (audio_backend.c).
 * Covers env gate default OFF, push/pull, ring wrap, underrun
 * silence+counter, overflow drop, volume/master/clamp, mono
 * int16 conversion, stop/start, flush, rate rejection, finite
 * loop expansion, play_begin/length, descriptor/voice_state
 * accounting, and a concurrent SPSC producer/consumer run.
 * Build: clang -O1 -Wall -Wextra audio_backend.c \
 *        audio_backend_test.c -pthread -o audio_backend_test */
#include "audio_backend.h"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int feq(float a, float b){ float d = a - b; return d < 1e-6f && d > -1e-6f; }
static Ac4AudioStats stats(void){ Ac4AudioStats s; ac4_audio_backend_stats(&s); return s; }
static void make_voice(Ac4AudioHandle h, uint16_t tag, uint16_t ch,
                       uint32_t rate, uint16_t bits){
    Ac4WaveFormat f; memset(&f, 0, sizeof f);
    f.format_tag = tag; f.channels = ch; f.sample_rate = rate;
    f.bits_per_sample = bits; f.channel_mask = ch == 2 ? 3 : 0;
    ac4_audio_create_source(0x1000, h, &f, 0, 1.0f, 0x2000);
}

/* Concurrent SPSC: producer submits sequence frames, consumer
 * renders; every content frame must be the next sequence value. */
#define SPSC_TOTAL 200000u
static Ac4AudioHandle spsc_voice;
static void *spsc_producer(void *arg){
    (void)arg;
    float buf[256 * 2];
    uint32_t sent = 0;
    while (sent < SPSC_TOTAL){
        uint32_t chunk = SPSC_TOTAL - sent;
        if (chunk > 256) chunk = 256;
        for (uint32_t i = 0; i < chunk; i++){
            float v = (float)((sent + i) % 100000u) / 100000.0f;
            buf[i * 2] = v; buf[i * 2 + 1] = -v;
        }
        uint32_t accepted = 0;
        int rc = ac4_audio_sink_submit_pcm_f32(spsc_voice, buf, chunk,
                                               0, &accepted);
        assert(rc == 0 || rc == 1 || rc == -3);
        sent += accepted;
        if (accepted < chunk) usleep(200); /* ring/desc full: retry */
    }
    return NULL;
}

int main(void){
    float L[2048], R[2048];

    /* 1. Env gate default OFF: init inert, no allocation path. */
    unsetenv("AC4_AUDIO_SINK");
    assert(ac4_audio_sink_enabled() == 0);
    assert(ac4_audio_backend_init(NULL) == 1);
    assert(ac4_audio_sink_start() == 1);
    assert(stats().enabled == 0 && stats().started == 0);
    L[0] = R[0] = 9.0f;
    assert(ac4_audio_sink_render_planar(L, R, 1) == -1);
    assert(L[0] == 0.0f && R[0] == 0.0f);
    assert(ac4_audio_sink_clock_frames() == 0);
    ac4_audio_backend_shutdown(); /* idempotent when disabled */

    /* 2. Force-enable, small ring (1024) for wrap/overflow. */
    Ac4AudioConfig cfg; memset(&cfg, 0, sizeof cfg);
    cfg.sample_rate = 48000; cfg.channels = 2; cfg.ring_frames = 1024;
    cfg.flags = AC4_AUDIO_CFG_FORCE_ENABLE;
    assert(ac4_audio_backend_init(&cfg) == 0);
    assert(ac4_audio_backend_init(&cfg) == 0); /* idempotent */
    assert(ac4_audio_is_apple() == 0);         /* recording backend */
    ac4_audio_create_engine(0x1000);
    ac4_audio_create_mastering(0x1000, 0x1001, 0, 48000);
    make_voice(0x3000, 0xfffe, 2, 48000, 32);  /* proven guest fmt */
    assert(stats().live_source_voices == 1);
    assert(stats().live_mastering_voices == 1);
    assert(ac4_audio_sink_start() == 0);
    assert(ac4_audio_sink_start() == 0);       /* idempotent */
    ac4_audio_voice_start(0x3000, 0, 0);

    /* 3. Basic push/pull + descriptor accounting. */
    float pcm4[8] = {0.1f,-0.1f, 0.2f,-0.2f, 0.3f,-0.3f, 0.4f,-0.4f};
    uint32_t accepted = 0;
    assert(ac4_audio_sink_submit_pcm_f32(0x3000, pcm4, 4, 0xaa,
                                         &accepted) == 0);
    assert(accepted == 4);
    uint32_t ctx = 0, queued = 0; uint64_t samples = 0;
    ac4_audio_voice_state(0x3000, &ctx, &queued, &samples);
    assert(ctx == 0xaa && queued == 1 && samples == 0);
    assert(ac4_audio_sink_render_planar(L, R, 4) == 4);
    for (int i = 0; i < 4; i++){
        assert(feq(L[i], pcm4[i * 2]) && feq(R[i], pcm4[i * 2 + 1]));
    }
    ac4_audio_voice_state(0x3000, &ctx, &queued, &samples);
    assert(queued == 0 && samples == 4);
    assert(stats().buffer_ends == 1 && stats().frames_rendered == 4);
    assert(stats().frames_consumed == 4 && feq(stats().peak, 0.4f));

    /* 4. Wrap: 1000 + 1000 frames through a 1024 ring. */
    static float big[1000 * 2];
    for (uint32_t round = 0; round < 2; round++){
        for (uint32_t i = 0; i < 1000; i++){
            float v = (float)(round * 1000 + i) / 10000.0f;
            big[i * 2] = v; big[i * 2 + 1] = -v;
        }
        assert(ac4_audio_sink_submit_pcm_f32(0x3000, big, 1000, 0,
                                             &accepted) == 0);
        assert(accepted == 1000);
        assert(ac4_audio_sink_render_planar(L, R, 1000) == 1000);
        for (uint32_t i = 0; i < 1000; i++){
            float v = (float)(round * 1000 + i) / 10000.0f;
            assert(feq(L[i], v) && feq(R[i], -v));
        }
    }

    /* 5. Underrun: silence, counters, clock + SamplesPlayed advance. */
    uint64_t clock0 = ac4_audio_sink_clock_frames();
    Ac4AudioStats s0 = stats();
    L[0] = R[0] = 9.0f;
    assert(ac4_audio_sink_render_planar(L, R, 100) == 0);
    assert(L[0] == 0.0f && R[99] == 0.0f);
    assert(ac4_audio_sink_clock_frames() == clock0 + 100);
    assert(stats().underrun_frames == s0.underrun_frames + 100);
    assert(stats().underruns == s0.underruns + 1);
    ac4_audio_voice_state(0x3000, &ctx, &queued, &samples);
    assert(samples == 4 + 2000 + 100);

    /* 6. Overflow: 2000 into empty 1024 ring, tail dropped. */
    static float over[2000 * 2];
    for (uint32_t i = 0; i < 2000; i++){
        over[i * 2] = (float)i / 10000.0f; over[i * 2 + 1] = 0.0f;
    }
    s0 = stats();
    assert(ac4_audio_sink_submit_pcm_f32(0x3000, over, 2000, 0,
                                         &accepted) == 1);
    assert(accepted == 1024);
    assert(stats().overflow_dropped_frames ==
           s0.overflow_dropped_frames + 976);
    /* Round6: ringed-frames counter (queue occupancy proof). */
    assert(stats().frames_submitted == s0.frames_submitted + 1024);
    assert(stats().dropped_submits == s0.dropped_submits + 1);
    assert(ac4_audio_sink_render_planar(L, R, 1024) == 1024);
    assert(feq(L[0], 0.0f) && feq(L[1023], 0.1023f));

    /* 7. Voice volume x master volume, then clamp. */
    float one[2] = {0.8f, -0.8f};
    ac4_audio_set_volume(0x3000, 0.5f, 0);
    ac4_audio_sink_set_master_volume(0.5f);
    assert(ac4_audio_sink_submit_pcm_f32(0x3000, one, 1, 0, NULL) == 0);
    assert(ac4_audio_sink_render_planar(L, R, 1) == 1);
    assert(feq(L[0], 0.2f) && feq(R[0], -0.2f));
    ac4_audio_set_volume(0x3000, 2.0f, 0);
    ac4_audio_sink_set_master_volume(1.0f);
    float hot[2] = {0.9f, -0.9f};
    s0 = stats();
    assert(ac4_audio_sink_submit_pcm_f32(0x3000, hot, 1, 0, NULL) == 0);
    assert(ac4_audio_sink_render_planar(L, R, 1) == 1);
    assert(feq(L[0], 1.0f) && feq(R[0], -1.0f));
    assert(stats().clipped_frames == s0.clipped_frames + 1);
    assert(feq(stats().peak, 1.8f)); /* pre-clamp peak */
    ac4_audio_set_volume(0x3000, 1.0f, 0);

    /* 8. play_begin/length + finite loop expansion + infinite. */
    float seq[10 * 2];
    for (int i = 0; i < 10; i++){ seq[i * 2] = i / 10.0f; seq[i * 2 + 1] = 0; }
    Ac4AudioBuffer buf; memset(&buf, 0, sizeof buf);
    buf.audio_bytes = sizeof seq; buf.play_begin = 3; buf.play_length = 2;
    buf.context_va = 0xbb;
    assert(ac4_audio_submit(0x3000, &buf, seq, sizeof seq) == 0);
    assert(ac4_audio_sink_render_planar(L, R, 2) == 2);
    assert(feq(L[0], 0.3f) && feq(L[1], 0.4f));
    memset(&buf, 0, sizeof buf);
    buf.audio_bytes = 16; buf.loop_begin = 0; buf.loop_length = 2;
    buf.loop_count = 2; /* 2 + 2*2 = 6 frames: ababab */
    float ab[4] = {0.1f, 0, 0.2f, 0};
    assert(ac4_audio_submit(0x3000, &buf, ab, sizeof ab) == 0);
    assert(ac4_audio_sink_render_planar(L, R, 6) == 6);
    assert(feq(L[0],0.1f) && feq(L[1],0.2f) && feq(L[2],0.1f) &&
           feq(L[3],0.2f) && feq(L[4],0.1f) && feq(L[5],0.2f));
    buf.loop_count = 255; /* infinite: first pass only, counted */
    s0 = stats();
    assert(ac4_audio_submit(0x3000, &buf, ab, sizeof ab) == 0);
    assert(stats().loop_unsupported == s0.loop_unsupported + 1);
    assert(ac4_audio_sink_render_planar(L, R, 2) == 2);

    /* 9. Stop keeps queued PCM, no underrun; flush discards. */
    assert(ac4_audio_sink_submit_pcm_f32(0x3000, pcm4, 4, 0, NULL) == 0);
    ac4_audio_voice_stop(0x3000, 0, 0);
    s0 = stats();
    assert(ac4_audio_sink_render_planar(L, R, 4) == 0);
    assert(stats().underrun_frames == s0.underrun_frames);
    ac4_audio_voice_start(0x3000, 0, 0);
    assert(ac4_audio_sink_render_planar(L, R, 4) == 4);
    assert(feq(L[3], 0.4f));
    assert(ac4_audio_sink_submit_pcm_f32(0x3000, pcm4, 4, 0, NULL) == 0);
    ac4_audio_flush(0x3000);
    s0 = stats();
    assert(ac4_audio_sink_render_planar(L, R, 4) == 0);
    assert(L[0] == 0.0f);
    assert(stats().flushed_buffers == s0.flushed_buffers + 1);
    ac4_audio_voice_state(0x3000, &ctx, &queued, &samples);
    assert(queued == 0);

    /* 10. Mono int16 conversion (second voice, first stopped). */
    ac4_audio_voice_stop(0x3000, 0, 0);
    make_voice(0x3001, 1, 1, 48000, 16);
    ac4_audio_voice_start(0x3001, 0, 0);
    int16_t mono[2] = {16384, -16384};
    memset(&buf, 0, sizeof buf); buf.audio_bytes = sizeof mono;
    assert(ac4_audio_submit(0x3001, &buf, mono, sizeof mono) == 0);
    assert(ac4_audio_sink_render_planar(L, R, 2) == 2);
    assert(feq(L[0], 0.5f) && feq(R[0], 0.5f));
    assert(feq(L[1], -0.5f) && feq(R[1], -0.5f));
    ac4_audio_destroy_voice(0x3001);
    assert(ac4_audio_submit(0x3001, &buf, mono, sizeof mono) == -3);

    /* 11. Rate mismatch rejected, unknown voice rejected. */
    make_voice(0x3002, 3, 2, 44100, 32);
    memset(&buf, 0, sizeof buf); buf.audio_bytes = 8;
    float f1[2] = {0.5f, 0.5f};
    s0 = stats();
    assert(ac4_audio_submit(0x3002, &buf, f1, sizeof f1) == -2);
    assert(stats().submit_rejected == s0.submit_rejected + 1);
    assert(ac4_audio_sink_submit_pcm_f32(0x9999, f1, 1, 0, NULL) == -3);
    ac4_audio_destroy_voice(0x3002);

    /* 12. Sink stop freezes clock; render silences. */
    assert(ac4_audio_sink_stop() == 0);
    clock0 = ac4_audio_sink_clock_frames();
    assert(ac4_audio_sink_render_planar(L, R, 64) == -1);
    assert(ac4_audio_sink_clock_frames() == clock0);
    assert(ac4_audio_sink_start() == 0);

    /* 13. Concurrent SPSC producer/consumer, sequence-verified. */
    ac4_audio_voice_start(0x3000, 0, 0);
    spsc_voice = 0x3000;
    pthread_t th;
    assert(pthread_create(&th, NULL, spsc_producer, NULL) == 0);
    uint32_t received = 0;
    while (received < SPSC_TOTAL){
        int pulled = ac4_audio_sink_render_planar(L, R, 512);
        assert(pulled >= 0);
        for (int i = 0; i < pulled && received < SPSC_TOTAL; i++){
            float v = (float)(received % 100000u) / 100000.0f;
            assert(feq(L[i], v) && feq(R[i], -v));
            received++;
        }
        if (!pulled) usleep(200);
    }
    assert(pthread_join(th, NULL) == 0);
    Ac4AudioStats fin = stats();
    printf("audio_backend_test PASS submits=%llu bytes=%llu rendered=%llu "
           "consumed=%llu buffer_ends=%llu underrun_frames=%llu "
           "underrun_events=%llu overflow_dropped=%llu clipped=%llu "
           "peak=%.4f spsc=%u\n",
           (unsigned long long)fin.submits,
           (unsigned long long)fin.submit_bytes,
           (unsigned long long)fin.frames_rendered,
           (unsigned long long)fin.frames_consumed,
           (unsigned long long)fin.buffer_ends,
           (unsigned long long)fin.underrun_frames,
           (unsigned long long)fin.underruns,
           (unsigned long long)fin.overflow_dropped_frames,
           (unsigned long long)fin.clipped_frames,
           (double)fin.peak, received);
    ac4_audio_backend_shutdown();
    assert(stats().enabled == 0);

    /* 14. Env-enabled init (no force flag) + clean shutdown. */
    setenv("AC4_AUDIO_SINK", "1", 1);
    assert(ac4_audio_sink_enabled() == 1);
    assert(ac4_audio_backend_init(NULL) == 0);
    assert(ac4_audio_sink_start() == 0);
    assert(ac4_audio_sink_stop() == 0);
    ac4_audio_backend_shutdown();
    unsetenv("AC4_AUDIO_SINK");
    printf("audio_backend_test env-gate PASS\n");

    /* 15. Round15: defaults, channel volumes + matrix applied,
     * truthful getters, mastering-only master volume, destroyed
     * slot reuse. */
    { Ac4AudioConfig c2; memset(&c2,0,sizeof c2);
      c2.flags=AC4_AUDIO_CFG_FORCE_ENABLE; c2.ring_frames=1024;
      assert(ac4_audio_backend_init(&c2)==0);
      ac4_audio_create_mastering(0x1000,0x1001,2,48000);
      make_voice(0x4000,3,2,48000,32);
      float gv=0,gc[2]={0,0},gm[4]={0,0,0,0};
      assert(ac4_audio_get_volume(0x4000,&gv)==1&&feq(gv,1.0f));
      assert(ac4_audio_get_channel_volumes(0x4000,2,gc)==1
             &&feq(gc[0],1.0f)&&feq(gc[1],1.0f));
      assert(ac4_audio_get_output_matrix(0x4000,2,2,gm)==1
             &&feq(gm[0],1.0f)&&feq(gm[1],0.0f)
             &&feq(gm[2],0.0f)&&feq(gm[3],1.0f));
      assert(ac4_audio_get_volume(0x9999,&gv)==0&&feq(gv,1.0f));
      /* unknown-voice SetVolume must not touch master */
      ac4_audio_set_volume(0x9999,0.25f,0);
      assert(feq(ac4_audio_sink_master_volume(),1.0f));
      ac4_audio_set_volume(0x1001,0.5f,0); /* mastering */
      assert(feq(ac4_audio_sink_master_volume(),0.5f));
      ac4_audio_sink_set_master_volume(1.0f);
      assert(ac4_audio_sink_start()==0);
      ac4_audio_voice_start(0x4000,0,0);
      float one[2]={0.4f,0.2f}; uint32_t acc=0;
      /* channel volumes L=0.5 R=0 -> L 0.2 R 0 */
      float cv[2]={0.5f,0.0f};
      ac4_audio_set_channel_volumes(0x4000,2,cv,0);
      assert(ac4_audio_sink_submit_pcm_f32(0x4000,one,1,0,&acc)==0&&acc==1);
      assert(ac4_audio_sink_render_planar(L,R,1)==1);
      assert(feq(L[0],0.2f)&&feq(R[0],0.0f));
      /* matrix swap L<->R with channel vols back to 1 */
      float cv1[2]={1.0f,1.0f}; ac4_audio_set_channel_volumes(0x4000,2,cv1,0);
      float swap[4]={0.0f,1.0f,1.0f,0.0f};
      ac4_audio_set_output_matrix(0x4000,2,2,swap,0);
      assert(ac4_audio_sink_submit_pcm_f32(0x4000,one,1,0,&acc)==0);
      assert(ac4_audio_sink_render_planar(L,R,1)==1);
      assert(feq(L[0],0.2f)&&feq(R[0],0.4f));
      assert(ac4_audio_get_output_matrix(0x4000,2,2,gm)==1&&feq(gm[1],1.0f));
      ac4_audio_set_frequency_ratio(0x4000,1.5f,0);
      assert(ac4_audio_get_frequency_ratio(0x4000,&gv)==1&&feq(gv,1.5f));
      ac4_audio_movie_set_volume(0.75f);
      assert(feq(ac4_audio_movie_volume(),0.75f));
      /* destroyed slot reuse with a fresh handle */
      Ac4AudioStats before=stats();
      ac4_audio_destroy_voice(0x4000);
      make_voice(0x4001,3,2,48000,32);
      Ac4AudioStats after=stats();
      assert(after.voices_destroyed==before.voices_destroyed+1);
      assert(after.voices_reused==before.voices_reused+1);
      assert(after.live_source_voices==1);
      assert(after.channel_vol_calls>=2&&after.matrix_calls>=1);
      ac4_audio_backend_shutdown(); }
    printf("audio_backend_test round15 PASS\n");
    return 0;
}
