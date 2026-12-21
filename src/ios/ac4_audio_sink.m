/* AC4 Apple audio sink (phase 34). See ac4_audio_sink.h and
 * src/runtime/AUDIO_DESIGN.md section 8.
 *
 * AVAudioEngine graph: AVAudioSourceNode (48 kHz float32 stereo,
 * standard/non-interleaved format) -> mainMixerNode -> output.
 * The source render block is the device clock: it pulls the
 * portable lock-free ring via ac4_audio_sink_render_planar() and
 * nothing else (no ObjC, no lock, no alloc, no log in the block).
 * Underrun is silence + the portable underrun counters; the sink
 * clock keeps advancing, which paces the guest
 * OnVoiceProcessingPassStart delivery: since phase 35 the
 * bootshims.c callback tick waits on
 * ac4_audio_sink_clock_frames() crossing quantum boundaries
 * instead of its host wall-clock deadline when both
 * AC4_AUDIO_CALLBACK=1 and AC4_AUDIO_SINK=1 (host recording
 * backend pulls one quantum per tick instead).
 *
 * Default OFF: a load-time constructor only registers platform
 * hooks with the portable core. No AVAudioSession is touched and
 * no engine exists until ac4_audio_sink_start() runs, which
 * requires AC4_AUDIO_SINK=1. ARC (project.yml CLANG_ENABLE_OBJC_ARC).
 *
 * Proof level: syntax-checked on Linux against hand-written shim
 * declarations (build/boot/phase34_audio/shim), NOT compiled
 * against the Apple SDK and NOT run on a device. First Mac/CI
 * build + Hamza device test are the real proof. */
#if defined(__APPLE__)
#import <Foundation/Foundation.h>
#import <AVFoundation/AVFoundation.h>
#include "ac4_audio_sink.h"
#include "../runtime/audio_backend.h"
#include <stdio.h>
#include <string.h>

#define AC4_SINK_SAMPLE_RATE 48000.0
/* Preferred IO buffer: 512 frames @48 kHz. The guest quantum is
 * 1024 frames with up to 4 buffers queued (phase 32), so the
 * device may pull smaller slices; render handles any frameCount
 * and the callback tick aggregates to quantum boundaries. The
 * session may grant a different duration - actual is logged. */
#define AC4_SINK_IO_BUFFER_SEC (512.0 / 48000.0)

static AVAudioEngine *g_engine;
static AVAudioSourceNode *g_source;
static AVAudioFormat *g_format;
static id g_interruption_observer;
static id g_route_observer;
static id g_config_observer;
static id g_active_observer; /* round9 foreground restart */
static int g_started;        /* sink wants audio (portable started) */
static int g_interrupted;    /* interruption began, awaiting end */
static Ac4AudioSinkAppleStats g_stats;

static int ac4_sink_engine_start_locked(void);
static void ac4_sink_observe(void);

static void ac4_sink_log_session(const char *what){
#if TARGET_OS_IOS
    AVAudioSession *s = [AVAudioSession sharedInstance];
    g_stats.session_sample_rate = s.sampleRate;
    g_stats.io_buffer_duration = s.IOBufferDuration;
    fprintf(stderr, "[audiosink-apple] %s session rate=%.0f io_buf=%.4fs "
            "engine_running=%d\n", what, s.sampleRate, s.IOBufferDuration,
            g_engine ? (int)g_engine.isRunning : 0);
#else
    fprintf(stderr, "[audiosink-apple] %s engine_running=%d\n", what,
            g_engine ? (int)g_engine.isRunning : 0);
#endif
    g_stats.engine_running = (g_engine && g_engine.isRunning) ? 1 : 0;
}

/* Restart after interruption-end / route / config change. Runs on
 * the notification queue (main), never in the render block. If the
 * restart fails the sink clock stays frozen and the guest parks;
 * the next route/config event retries. No wall-clock fallback:
 * a timer-paced guest against a dead device would drift. */
static void ac4_sink_restart(const char *why){
    if (!g_started || g_interrupted) return;
    if (g_engine && g_engine.isRunning) return;
    g_stats.restarts++;
    fprintf(stderr, "[audiosink-apple] restart (%s) attempt=%u\n",
            why, g_stats.restarts);
    if (ac4_sink_engine_start_locked() != 0)
        fprintf(stderr, "[audiosink-apple] restart (%s) FAILED, "
                "clock frozen until next event\n", why);
    ac4_sink_log_session(why);
}

static void ac4_sink_observe(void){
    if (g_config_observer) return; /* registered once */
    NSNotificationCenter *nc = [NSNotificationCenter defaultCenter];
    g_config_observer = [nc addObserverForName:
        AVAudioEngineConfigurationChangeNotification
        object:nil queue:[NSOperationQueue mainQueue]
        usingBlock:^(NSNotification *note){
            (void)note;
            g_stats.config_changes++;
            /* Output format/route changed under the engine; the
             * source format stays 48 kHz stereo and the mixer
             * reconverts. Engine stops itself on config change. */
            ac4_sink_restart("config-change");
        }];
#if TARGET_OS_IOS
    g_interruption_observer = [nc addObserverForName:
        AVAudioSessionInterruptionNotification
        object:nil queue:[NSOperationQueue mainQueue]
        usingBlock:^(NSNotification *note){
            NSNumber *type = note.userInfo[AVAudioSessionInterruptionTypeKey];
            if (type.unsignedIntegerValue ==
                AVAudioSessionInterruptionTypeBegan){
                g_stats.interruptions++;
                g_interrupted = 1;
                if (g_engine) [g_engine pause];
                fprintf(stderr, "[audiosink-apple] interruption began, "
                        "engine paused, clock frozen\n");
            } else if (type.unsignedIntegerValue ==
                       AVAudioSessionInterruptionTypeEnded){
                g_interrupted = 0;
                NSNumber *opts =
                    note.userInfo[AVAudioSessionInterruptionOptionKey];
                BOOL resume = opts &&
                    (opts.unsignedIntegerValue &
                     AVAudioSessionInterruptionOptionShouldResume);
                fprintf(stderr, "[audiosink-apple] interruption ended "
                        "should_resume=%d\n", (int)resume);
                if (resume) ac4_sink_restart("interruption-ended");
            }
            ac4_sink_log_session("interruption");
        }];
    /* Round9: interruption-ended without ShouldResume left the
     * engine paused forever (clock frozen, guest parked) with
     * no retry until a route/config event. Foreground return
     * restarts if the sink wants audio and no interruption is
     * active. Name as string: no UIKit import in this TU. */
    g_active_observer = [nc addObserverForName:
        @"UIApplicationDidBecomeActiveNotification"
        object:nil queue:[NSOperationQueue mainQueue]
        usingBlock:^(NSNotification *note){
            (void)note; ac4_sink_restart("did-become-active"); }];
    g_route_observer = [nc addObserverForName:
        AVAudioSessionRouteChangeNotification
        object:nil queue:[NSOperationQueue mainQueue]
        usingBlock:^(NSNotification *note){
            NSNumber *reason =
                note.userInfo[AVAudioSessionRouteChangeReasonKey];
            g_stats.route_changes++;
            fprintf(stderr, "[audiosink-apple] route change reason=%lu\n",
                    (unsigned long)reason.unsignedIntegerValue);
            /* OldDeviceUnavailable (headphones unplugged) pauses
             * playback by policy in many apps; here the game keeps
             * running on the new route. The engine usually keeps
             * running across a route change; restart only if it
             * stopped (config-change notification also fires). */
            ac4_sink_restart("route-change");
        }];
#endif
}

static int ac4_sink_engine_start_locked(void){
    NSError *err = nil;
#if TARGET_OS_IOS
    AVAudioSession *session = [AVAudioSession sharedInstance];
    if (![session setCategory:AVAudioSessionCategoryPlayback error:&err]){
        fprintf(stderr, "[audiosink-apple] setCategory FAILED %s\n",
                err.localizedDescription.UTF8String);
        g_stats.start_failures++;
        return -1;
    }
    [session setPreferredSampleRate:AC4_SINK_SAMPLE_RATE error:NULL];
    [session setPreferredIOBufferDuration:AC4_SINK_IO_BUFFER_SEC error:NULL];
    if (![session setActive:YES error:&err]){
        fprintf(stderr, "[audiosink-apple] setActive FAILED %s\n",
                err.localizedDescription.UTF8String);
        g_stats.start_failures++;
        return -1;
    }
#endif
    if (!g_engine){
        g_engine = [[AVAudioEngine alloc] init];
        g_format = [[AVAudioFormat alloc]
            initStandardFormatWithSampleRate:AC4_SINK_SAMPLE_RATE
                                    channels:2];
        /* Render block: device clock. C only - pulls the portable
         * ring, fills L/R planes, silence on underrun. Captures
         * nothing, so no retain cycle and no ObjC in RT path. */
        g_source = [[AVAudioSourceNode alloc] initWithFormat:g_format
            renderBlock:^OSStatus(BOOL *isSilence,
                                  const AudioTimeStamp *timestamp,
                                  AVAudioFrameCount frameCount,
                                  AudioBufferList *outputData){
                (void)timestamp;
                if (!outputData || outputData->mNumberBuffers < 2 ||
                    !outputData->mBuffers[0].mData ||
                    !outputData->mBuffers[1].mData){
                    if (isSilence) *isSilence = YES;
                    return noErr;
                }
                float *left = (float *)outputData->mBuffers[0].mData;
                float *right = (float *)outputData->mBuffers[1].mData;
                outputData->mBuffers[0].mDataByteSize =
                    frameCount * (UInt32)sizeof(float);
                outputData->mBuffers[1].mDataByteSize =
                    frameCount * (UInt32)sizeof(float);
                int pulled = ac4_audio_sink_render_planar(
                    left, right, (uint32_t)frameCount);
                if (isSilence) *isSilence = pulled <= 0 ? YES : NO;
                return noErr;
            }];
        [g_engine attachNode:g_source];
        [g_engine connect:g_source
                       to:g_engine.mainMixerNode
                   format:g_format];
        g_engine.mainMixerNode.outputVolume = 1.0f;
        /* Master volume lives in the portable render mix so host
         * recording and Apple output apply identical gain. */
    }
    ac4_sink_observe();
    [g_engine prepare];
    err = nil;
    if (![g_engine startAndReturnError:&err]){
        fprintf(stderr, "[audiosink-apple] engine start FAILED %s\n",
                err.localizedDescription.UTF8String);
        g_stats.start_failures++;
        return -1;
    }
    ac4_sink_log_session("start");
    return 0;
}

int ac4_audio_sink_apple_start(void){
    g_started = 1;
    g_interrupted = 0;
    int rc = ac4_sink_engine_start_locked();
    if (rc) g_started = 0;
    return rc;
}
int ac4_audio_sink_apple_stop(void){
    g_started = 0;
    g_interrupted = 0;
    if (g_engine) [g_engine stop];
#if TARGET_OS_IOS
    NSError *err = nil;
    [[AVAudioSession sharedInstance]
        setActive:NO
        withOptions:AVAudioSessionSetActiveOptionNotifyOthersOnDeactivation
        error:&err];
#endif
    ac4_sink_log_session("stop");
    return 0;
}
void ac4_audio_sink_apple_stats(Ac4AudioSinkAppleStats *out){
    if (!out) return;
    (void)g_interruption_observer; (void)g_route_observer;
    (void)g_config_observer; (void)g_active_observer; /* retained */
    *out = g_stats;
    out->engine_running = (g_engine && g_engine.isRunning) ? 1 : 0;
}

static int ac4_sink_hook_start(void *ctx){
    (void)ctx; return ac4_audio_sink_apple_start();
}
static int ac4_sink_hook_stop(void *ctx){
    (void)ctx; return ac4_audio_sink_apple_stop();
}
void ac4_audio_sink_apple_register(void){
    ac4_audio_sink_set_platform_hooks(ac4_sink_hook_start,
                                      ac4_sink_hook_stop, NULL);
}
/* Load-time registration only: stores two function pointers in the
 * portable core. No session/engine/audio state is touched until
 * the env-gated portable sink starts. */
__attribute__((constructor))
static void ac4_audio_sink_ctor(void){
    ac4_audio_sink_apple_register();
}
#else /* !__APPLE__: empty TU, portable recording backend serves. */
#include "ac4_audio_sink.h"
#include <string.h>
void ac4_audio_sink_apple_register(void){}
int ac4_audio_sink_apple_start(void){ return -1; }
int ac4_audio_sink_apple_stop(void){ return 0; }
void ac4_audio_sink_apple_stats(Ac4AudioSinkAppleStats *out){
    if (out) memset(out, 0, sizeof *out);
}
#endif
