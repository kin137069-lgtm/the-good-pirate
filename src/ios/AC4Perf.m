#import "AC4Perf.h"
#import "AC4Settings.h"
#import "AC4Input.h" /* round9 control counters */
#import "AC4Log.h"
#include <mach/mach.h>
#include <dlfcn.h> /* runtime lookup only, see availableMemoryBytes */
#include "../metal/metal_backend.h"
#include "../runtime/audio_backend.h"
#include "../runtime/input_state.h"
#include "../runtime/kernel32.h" /* round6 io stats */
#include "../runtime/bink_video.h" /* round6 bink stats */
/* Round12 build identity for verdict/session lines: tail-trim
 * can cut the launch line, so every verdict/session line
 * carries ver=<short>/<build> from the bundle, read once. */
static NSString *AC4BuildVer(void){
    static NSString *v; static dispatch_once_t o;
    dispatch_once(&o,^{
        NSDictionary *info=NSBundle.mainBundle.infoDictionary;
        NSString *s=info[@"CFBundleShortVersionString"];
        NSString *b=info[@"CFBundleVersion"];
        v=[NSString stringWithFormat:@"%@/%@",
           s.length?s:@"?",b.length?b:@"?"];});
    return v;}
@implementation AC4Perf{ NSTimer*_timer; NSFileHandle*_log;
    uint64_t _lastPresents; NSDate*_lastTime; double _fps;
    uint64_t _ticks;
    /* Phase86 recent-window verdict state. */
    uint64_t _vErr,_vDisc,_vGpuSum,_vGpuN,_vBinds,_vPresents;
    uint64_t _vSkipPipe,_vBlits;
    uint64_t _vPasses,_vAttach,_vCopy,_vMaps; /* phase93 */
    uint64_t _vAttachLd,_vAttachSt; /* round4 */
    Ac4IoStats _vIo; uint64_t _vSyncPipeUs,_vTexUpUs;
    Ac4MetalStats _v113; uint64_t _v113Underrun; /* phase113 */
    uint64_t _vCommitWaitUs,_vLockWaitUs,_vUnderrun; /* round6 */
    /* Phase88 session maxima for persistent summary. */
    double _maxFps,_maxRamMB; uint64_t _maxPresents; }
+ (instancetype)shared{static AC4Perf*s;static dispatch_once_t o;
    dispatch_once(&o,^{s=[AC4Perf new];});return s;}
+ (uint64_t)physFootprintBytes{
    task_vm_info_data_t info;mach_msg_type_number_t n=TASK_VM_INFO_COUNT;
    if(task_info(mach_task_self(),TASK_VM_INFO,(task_info_t)&info,&n)!=KERN_SUCCESS)
        return 0;return info.phys_footprint;}
+ (uint64_t)availableMemoryBytes{
    /* Deployment target is iOS 14, entitlement + this API are iOS 15+.
     * NEVER import os_proc_available_memory directly: as a weak-def
     * import it killed the app in dyld before main under LiveContainer
     * (Hamza device photo 2026-12-18, "Expected as weak-def export").
     * Resolve it at runtime instead; missing symbol reports 0
     * (unknown) instead of guessing. The value is limit-minus-
     * footprint at call time and can move with system pressure, so
     * limit=fp+avail is sampled, not fixed. */
    typedef size_t (*Ac4AvailFn)(void);
    static Ac4AvailFn fn; static BOOL looked;
    if(!looked){looked=YES;
        fn=(Ac4AvailFn)dlsym(RTLD_DEFAULT,"os_proc_available_memory");}
    return fn?fn():0;}
+ (void)logLaunchMemory{
    uint64_t fp=AC4Perf.physFootprintBytes,av=AC4Perf.availableMemoryBytes;
    uint64_t lim=av?fp+av:0;uint32_t cap=AC4Settings.shared.appBudgetMB;
    /* Verdict is a reading aid, not a claim: phase 43 measured ~2.35 GB
     * with the entitlement and ~1.2-1.5 GB without on 4 GB hardware. */
    NSString*v=!av?@"unknown":(lim>=2048ull*1048576?@"likely":@"unlikely");
    AC4Log(@"AC4PERF launch ram=%.0fMB avail=%.0fMB limit=%.0fMB cap=%uMB "
           "increased_mem=%@ ios=%@",fp/1048576.0,av/1048576.0,lim/1048576.0,
           cap,v,NSProcessInfo.processInfo.operatingSystemVersionString);}
- (double)fps{return _fps;}
- (uint64_t)footprintBytes{return AC4Perf.physFootprintBytes;}
- (uint64_t)availableBytes{return AC4Perf.availableMemoryBytes;}
- (uint64_t)memoryLimitBytes{uint64_t av=self.availableBytes;
    return av?self.footprintBytes+av:0;}
- (NSString *)line{Ac4MetalStats st;ac4_metal_stats(&st);
    uint64_t fp=self.footprintBytes,av=self.availableBytes;
    uint64_t lim=av?fp+av:0;uint32_t cap=AC4Settings.shared.appBudgetMB;
    return [NSString stringWithFormat:
      @"AC4PERF ram=%.0fMB cap=%uMB fps=%.1f presents=%llu draws=%llu "
       "indexed=%llu dispatch=%llu pipelines=%u evictions=%u astc_ph=%llu "
       "att=%llu/%llu/%llu skip_rt=%llu skip_pipe=%llu skip_ib=%llu "
       "copy_region=%llu resolves=%llu blits=%llu def=%llu/%llu "
       "pressure=%llu drawable_skip=%llu tex_down=%llu fb_rt=%llu/%llu "
       "avail=%.0fMB limit=%.0fMB cb=%llu/%llu err=%llu tout=%llu gpu=%lluMB bg=%llu/%llu",
      fp/1048576.0,cap,_fps,(unsigned long long)st.presents,
      (unsigned long long)st.draws,(unsigned long long)st.draw_indexed,
      (unsigned long long)st.dispatches,ac4_metal_live_pipelines(),
      ac4_metal_pipeline_evictions(),(unsigned long long)st.astc_placeholders,
      (unsigned long long)st.draw_attempts,
      (unsigned long long)st.indexed_attempts,
      (unsigned long long)st.dispatch_attempts,
      (unsigned long long)st.skipped_no_rt,
      (unsigned long long)st.skipped_no_pipeline,
      (unsigned long long)st.skipped_no_ib,
      (unsigned long long)st.copy_regions,
      (unsigned long long)st.resolves,
      (unsigned long long)st.present_blits,
      (unsigned long long)st.deferred_recorded,
      (unsigned long long)st.deferred_executed,
      (unsigned long long)st.pressure_events,
      (unsigned long long)st.drawable_skips,
      (unsigned long long)st.tex_budget_downgrades,
      (unsigned long long)st.fallback_rt_draws,
      (unsigned long long)st.fallback_rt_clears,
      av/1048576.0,lim/1048576.0,
      (unsigned long long)st.cb_inflight,(unsigned long long)st.cb_completed,
      (unsigned long long)st.cb_errors,(unsigned long long)st.cb_timeouts,
      (unsigned long long)st.gpu_alloc_mb,
      (unsigned long long)st.background_presents,
      (unsigned long long)st.background_discards];}
- (void)tick{Ac4MetalStats st;ac4_metal_stats(&st);NSDate*now=[NSDate date];
    if(_lastTime){double dt=[now timeIntervalSinceDate:_lastTime];
        if(dt>0)_fps=(st.presents-_lastPresents)/dt;}
    _lastPresents=st.presents;_lastTime=now;
    /* Phase88: session maxima sampled every tick (2s). */
    if(st.dispatches && _fps>_maxFps)_maxFps=_fps;
    { double r=self.footprintBytes/1048576.0;
      if(r>_maxRamMB)_maxRamMB=r; }
    if(st.presents>_maxPresents)_maxPresents=st.presents;
    NSString*l=[self.line stringByAppendingString:@"\n"];
    AC4Log(@"%@",self.line); /* NSLog + Documents/ac4.log */
    /* Phase77 AC4VERDICT (Hamza: logs must tell if it works):
     * one cheap sampled line every 5th tick (~10s), flushed via
     * AC4Log like AC4PERF, inside the existing <256KB tail caps.
     * red=FAIL iff GPU cb errors while dispatching (0.75 shape:
     * err=454 dispatch=5725); OK_CANDIDATE = dispatching with
     * err=0 (photo still governs); WAIT = scene not reached.
     * sound=OK iff submits>0 and peak>0.01; control=OK iff guest
     * input fills served with nonzero snapshots. */
    if((++_ticks % 5) == 1){
        Ac4MetalStats st; ac4_metal_stats(&st);
        Ac4AudioStats au; ac4_audio_backend_stats(&au);
        Ac4IoStats io; ac4_k32_io_stats(&io); /* round6 */
        Ac4Win22Stats w22; ac4_win22_stats(&w22); /* round22 */
        Ac4Crt23Stats c23; ac4_crt23_stats(&c23); /* round23 */
        Ac4Net24Stats n24; ac4_net24_stats(&n24); /* round24 */
        Ac4Io28Stats i28; ac4_io28_stats(&i28); /* round28 */
        Ac4ArenaStats ar; ac4_arena_stats(&ar); /* round7 */
        Ac4BinkStats bk; ac4_bink_stats(&bk);
        int64_t au_queue_ms = (int64_t)((int64_t)au.frames_submitted -
            (int64_t)au.frames_consumed) / 48;
        uint64_t kb=0,mouse=0,nonzero=0;
        ac4_input_stats(&kb,&mouse,&nonzero);
        Ac4InputStats inp; ac4_input_stats2(&inp); /* round9 */
        const char *red = st.cb_errors ? "FAIL" :
            (st.dispatches ? "OK_CANDIDATE" : "WAIT");
        const char *sound = (au.submits && au.peak > 0.01f) ? "OK" :
            (au.submits ? "SILENT_PCM" : "WAIT");
        /* Round9: pad-only input counts (was kb/mouse only). */
        const char *control = (nonzero||inp.pad_nonzero) ? "OK" :
            ((kb||mouse||inp.pad_fills) ? "POLLING" : "WAIT");
        /* Phase78 blue/fps/ram verdicts (photo still governs):
         * blue=OK_CANDIDATE iff dispatching, err=0, write-mask
         * remaps applied and structured lens binds flowing
         * (0.76 blue/teal shape: lens=0 ph=0, mask cast);
         * fps LOW<15 OK>=15 in scene; ram OVER iff footprint
         * exceeds the preset cap (forced Low cap2048 on 4GB). */
        double ramMB = self.footprintBytes/1048576.0;
        uint32_t capMB = AC4Settings.shared.appBudgetMB;
        const char *blue = st.cb_errors ? "FAIL" :
            (!st.dispatches ? "WAIT" :
             (st.write_mask_remaps && st.lens_binds)
                 ? "OK_CANDIDATE" : "CHECK");
        /* Phase88: watch/blocks as vars so the persistent
         * session summary carries the exact same verdicts. */
        const char *watch = !st.dispatches ? "WAIT" :
            (_fps >= 20.0 && st.frame_p95_ms <= 66 &&
             st.cb_errors == _vErr &&
             st.discarded_frames == _vDisc) ? "OK" : "LOW";
        const char *blocks = !st.dispatches ? "WAIT" :
            (st.cb_errors != _vErr ||
             st.discarded_frames != _vDisc ||
             st.skipped_no_pipeline != _vSkipPipe ||
             (st.presents > _vPresents &&
              st.present_blits == _vBlits)) ? "CHECK" : "OK_CANDIDATE";
        const char *fpsv = !st.dispatches ? "WAIT" :
            (_fps >= 15.0 ? "OK" : "LOW");
        const char *ramv = ramMB > capMB ? "OVER" : "OK";
        /* 0.92: verdict was ONE NSString format with 788 args;
         * 0.91 device log: NSCocoaErrorDomain 2048 Overflow
         * + (null) every verdict tick, all census fields lost.
         * Same fields/args/order (arg comments dropped), split
         * into 9 AC4Log lines: AC4VERDICT head + AC4CENSUS92. */
        AC4Log(@"AC4VERDICT ver=%@ red=%s err=%llu dispatch=%llu presents=%llu "
               "ram=%.0fMB cap=%uMB fps=%.1f gpu=%lluMB pipes=%u evict=%llu "
               "ph=depth%llu/cmp%llu/tex3d%llu/ms%llu/cube%llu/array%llu "
               "wrong_class=%llu lens=%llu uav_missing=%llu "
               "sound=%s submits=%llu peak=%.3f underrun=%llu "
               "control=%s kb=%llu mouse=%llu nonzero=%llu "
               "blue=%s mask_remap=%llu astc_ph=%llu astc_filled=%llu "
               "meta=%llu skip_pipe=%llu pressure=%llu "
               "sync_pipe=%llu pipe_fail=%llu ph_shader=%llu ph_pipe=%llu built=%llu cs_pipe=%llu "
               "fpsv=%s ramv=%s preset=%ld "
               "pipe_hits=%llu tex=%lluMB rt=%llu samp=%llu buf=%lluMB fn=%llu "
               "clear_red=%llu mask1=%llu arch=%llu/%llu tout=%llu fb=%llu "
               "om_clobber=%llu fog_uav=%llu/%llu fog_loop=%lld drw_skip=%llu "
               "scale=%ld%% swap=%llux%llu texq=%ld fx=%ld "
               "frame_p50=%llums p95=%llums max=%llums n=%llu "
               "discarded=%llu fog_skip=%llu mip_drop=%llu rt_priv=%llu "
               "au_rendered=%llu au_consumed=%llu au_drift_ms=%lld watch=%s "
               "gpu_ms_avg=%llu gpu_ms_max=%llu binds_per_frame=%llu "
               "passes=%llu indices=%llu recipes=%llu/%llu msaa_fx=%llu "
               "pace_waits=%llu pace_wait_ms=%llu err_new=%llu disc_new=%llu ",
               AC4BuildVer(),
               red,
               (unsigned long long)st.cb_errors,
               (unsigned long long)st.dispatches,
               (unsigned long long)st.presents,
               self.footprintBytes/1048576.0,
               AC4Settings.shared.appBudgetMB,
               _fps,
               (unsigned long long)st.gpu_alloc_mb,
               ac4_metal_live_pipelines(),
               (unsigned long long)ac4_metal_pipeline_evictions(),
               (unsigned long long)st.ph_depth,
               (unsigned long long)st.ph_cmp,
               (unsigned long long)st.ph_tex3d,
               (unsigned long long)st.ph_ms,
               (unsigned long long)st.ph_cube,
               (unsigned long long)st.ph_array,
               (unsigned long long)st.wrong_class_binds,
               (unsigned long long)st.lens_binds,
               (unsigned long long)st.uav_missing_dispatch,
               sound,
               (unsigned long long)au.submits,
               au.peak,
               (unsigned long long)au.underrun_frames,
               control,
               (unsigned long long)kb,
               (unsigned long long)mouse,
               (unsigned long long)nonzero,
               blue,
               (unsigned long long)st.write_mask_remaps,
               (unsigned long long)st.astc_placeholders,
               (unsigned long long)st.astc_ph_filled,
               (unsigned long long)st.meta_restored,
               (unsigned long long)st.skipped_no_pipeline,
               (unsigned long long)st.pressure_events,
               (unsigned long long)st.sync_pipe_compiles,
               (unsigned long long)st.pipe_failures,
               (unsigned long long)st.placeholder_shaders,
               (unsigned long long)st.placeholder_pipelines,
               (unsigned long long)st.shaders_built,
               (unsigned long long)st.cs_pipelines_built,
               fpsv,
               ramv,
               (long)AC4Settings.shared.resolvedPreset,
               (unsigned long long)st.pipe_cache_hits,
               (unsigned long long)st.tex_resident_mb,
               (unsigned long long)st.tex_rt_mb,
               (unsigned long long)st.tex_sampled_mb,
               (unsigned long long)st.buf_resident_mb,
               (unsigned long long)st.fn_cache,
               (unsigned long long)st.clear_red,
               (unsigned long long)st.mask_red_only,
               (unsigned long long)st.archive_ok,
               (unsigned long long)st.archive_fail,
               (unsigned long long)st.cb_timeouts,
               (unsigned long long)st.fallback_rt_draws,
               (unsigned long long)st.om_uav_would_clobber_cs,
               (unsigned long long)st.fog_dispatch_uav_ok,
               (unsigned long long)st.fog_dispatch_uav_missing,
               (long long)st.last_fog_cb2_loop,
               (unsigned long long)st.present_drawable_skipped_inflight,
               (long)AC4Settings.shared.renderScalePct,
               (unsigned long long)st.swap_w,
               (unsigned long long)st.swap_h,
               (long)AC4Settings.shared.textureQuality,
               (long)AC4Settings.shared.effectsQuality,
               (unsigned long long)st.frame_p50_ms,
               (unsigned long long)st.frame_p95_ms,
               (unsigned long long)st.frame_max_ms,
               (unsigned long long)st.frame_samples,
               (unsigned long long)st.discarded_frames,
               (unsigned long long)st.fog_skipped_fx,
               (unsigned long long)st.tex_mip_dropped,
               (unsigned long long)st.rt_private,
               (unsigned long long)au.frames_rendered,
               (unsigned long long)au.frames_consumed,
               (long long)au_queue_ms,
               watch,
               (unsigned long long)((st.gpu_cb_n > _vGpuN) ? (st.gpu_ms_sum - _vGpuSum) / (st.gpu_cb_n - _vGpuN) : 0),
               (unsigned long long)st.gpu_ms_max,
               (unsigned long long)((st.presents > _vPresents) ? (st.bind_api_calls - _vBinds) / (st.presents - _vPresents) : 0),
               (unsigned long long)st.render_passes,
               (unsigned long long)st.indices_total,
               (unsigned long long)st.recipes_prebuilt,
               (unsigned long long)st.recipes_recorded,
               (unsigned long long)st.msaa_downgraded_fx,
               (unsigned long long)st.pace_waits,
               (unsigned long long)st.pace_wait_ms,
               (unsigned long long)(st.cb_errors - _vErr),
               (unsigned long long)(st.discarded_frames - _vDisc));
        AC4Log(@"AC4CENSUS92 part=2a/9 blocks=%s blits_new=%llu skip_new=%llu recipes_seed=%llu/%llu rain_skip=%llu rain_loop=%lld passes_pf=%llu attach_mb_pf=%llu copy_mb_pf=%llu maps_pf=%llu ring_full=%llu clear_pass=%llu clear_coal=%llu blit_retry=%llu clear_pend=%llu clear_drop=%llu brk_copy=%llu brk_disp=%llu brk_rt=%llu ring_ovf=%llu ring_back=%llu ph_srv=%llu pipe_fail_vs=%08x pipe_fail_ps=%08x om_dedup=%llu cb_stale=%llu big_ps=%llu/%llu lens_skip=%llu big_ps_quad=%llu big_ps_geo=%llu attach_ld_mb_pf=%llu attach_st_mb_pf=%llu load_pass=%llu mrt_pass=%llu ds_only=%llu shadow_ps_create=%llu load_rd_ms=%llu load_forge_ms=%llu load_wr_ms=%llu load_open_ms=%llu load_flush_ms=%llu load_wait_ms=%llu load_pipe_ms=%llu load_texup_ms=%llu load_commit_ms=%llu load_lock_ms=%llu",
               blocks,
               (unsigned long long)(st.present_blits - _vBlits),
               (unsigned long long)(st.skipped_no_pipeline - _vSkipPipe),
               (unsigned long long)st.recipes_seeded,
               (unsigned long long)st.recipes_seed_total,
               (unsigned long long)st.rain_skipped_fx,
               (long long)st.last_rain_cb2_loop,
               (unsigned long long)((st.presents > _vPresents) ? (st.render_passes - _vPasses) / (st.presents - _vPresents) : 0),
               (unsigned long long)((st.presents > _vPresents) ? ((st.attach_bytes - _vAttach) >> 20) / (st.presents - _vPresents) : 0),
               (unsigned long long)((st.presents > _vPresents) ? ((st.copy_bytes - _vCopy) >> 20) / (st.presents - _vPresents) : 0),
               (unsigned long long)((st.presents > _vPresents) ? (st.maps - _vMaps) / (st.presents - _vPresents) : 0),
               (unsigned long long)st.ring_full_maps,
               (unsigned long long)st.clear_passes,
               (unsigned long long)st.clear_coalesced,
               (unsigned long long)st.present_blit_retries,
               (unsigned long long)st.clear_pended,
               (unsigned long long)st.clear_dropped,
               (unsigned long long)st.pass_break_copy,
               (unsigned long long)st.pass_break_dispatch,
               (unsigned long long)st.pass_break_rt,
               (unsigned long long)st.ring_overflow_maps,
               (unsigned long long)st.ring_backing_maps,
               (unsigned long long)st.placeholder_srv_binds,
               st.last_pipe_fail_vs,
               st.last_pipe_fail_ps,
               (unsigned long long)st.om_dedup,
               (unsigned long long)st.cb_stale_resolves,
               (unsigned long long)st.big_ps_draws,
               (unsigned long long)st.big_ps_indices,
               (unsigned long long)st.lens_setbytes_skipped,
               (unsigned long long)st.big_ps_quad_draws,
               (unsigned long long)st.big_ps_geo_draws,
               (unsigned long long)((st.presents > _vPresents) ? ((st.attach_load_bytes - _vAttachLd) >> 20) / (st.presents - _vPresents) : 0),
               (unsigned long long)((st.presents > _vPresents) ? ((st.attach_store_bytes - _vAttachSt) >> 20) / (st.presents - _vPresents) : 0),
               (unsigned long long)st.load_action_passes,
               (unsigned long long)st.mrt_passes,
               (unsigned long long)st.ds_only_passes,
               (unsigned long long)st.shadow_ps_creates,
               (unsigned long long)((io.read_us-_vIo.read_us)/1000),
               (unsigned long long)((io.forge_read_us-_vIo.forge_read_us)/1000),
               (unsigned long long)((io.write_us-_vIo.write_us)/1000),
               (unsigned long long)((io.open_us-_vIo.open_us)/1000),
               (unsigned long long)((io.flush_us-_vIo.flush_us)/1000),
               (unsigned long long)((io.wait_us-_vIo.wait_us)/1000),
               (unsigned long long)((st.sync_pipe_us-_vSyncPipeUs)/1000),
               (unsigned long long)((st.tex_upload_us-_vTexUpUs)/1000),
               (unsigned long long)((st.commit_wait_us-_vCommitWaitUs)/1000),
               (unsigned long long)((st.lock_wait_us-_vLockWaitUs)/1000));
        AC4Log(@"AC4CENSUS92 part=2b/9 io_rd_mb=%llu io_forge_mb=%llu io_wr_mb=%llu save_wr_kb=%llu io_lock_ms=%llu wait_max_ms=%llu guest_low=%llu/%llu bink=%llu/%llu/%llu/%llu/%llu bink_decode_ms=%llu uplay_save_wr=%llu au_queue_ms=%lld au_underrun_new=%llu ram_split=gpu%llu tex%llu rt%llu samp%llu buf%llu pad%llu fixed%llu ovf%llu guest_heap%llu guest_va%llu live=b%llu/t%llu/v%llu/s%llu/sh%llu destroys=%llu astc_ph_live=%llu arch_add_fail=%llu pipe_fail_distinct=%llu pipe_fail_first=%08x/%08x pressure_freed_mb=%llu drawable_wait_max_ms=%llu prebuild93=cap%llu/passdesc%llu/%llu/vtxdesc%llu/%llu/fnkept%llu seg97=commits%llu/disc%llu",
               (unsigned long long)(io.read_bytes>>20),
               (unsigned long long)(io.forge_read_bytes>>20),
               (unsigned long long)(io.write_bytes>>20),
               (unsigned long long)(io.save_write_bytes>>10),
               (unsigned long long)(io.lock_wait_us/1000),
               (unsigned long long)(io.wait_max_us/1000),
               (unsigned long long)io.guest_low_reads,
               (unsigned long long)io.guest_low_writes_suppressed,
               (unsigned long long)bk.opens,
               (unsigned long long)bk.doframe,
               (unsigned long long)bk.decoded,
               (unsigned long long)bk.black_fallback,
               (unsigned long long)bk.skipped,
               (unsigned long long)(bk.decode_us/1000),
               (unsigned long long)bk.uplay_save_writes,
               (long long)au_queue_ms,
               (unsigned long long)(au.underrun_frames-_vUnderrun),
               (unsigned long long)st.gpu_alloc_mb,
               (unsigned long long)st.tex_resident_mb,
               (unsigned long long)st.tex_rt_mb,
               (unsigned long long)st.tex_sampled_mb,
               (unsigned long long)st.buf_resident_mb,
               (unsigned long long)st.buf_pad_mb,
               (unsigned long long)st.fixed_mb,
               (unsigned long long)st.ovf_mb,
               (unsigned long long)(ar.heap_used>>20),
               (unsigned long long)(ar.va_used>>20),
               (unsigned long long)st.live_buf,
               (unsigned long long)st.live_tex,
               (unsigned long long)st.live_view,
               (unsigned long long)st.live_state,
               (unsigned long long)st.live_shader,
               (unsigned long long)st.destroys,
               (unsigned long long)st.astc_ph_live,
               (unsigned long long)st.arch_add_fail,
               (unsigned long long)st.pipe_fail_distinct,
               st.first_pipe_fail_vs,
               st.first_pipe_fail_ps,
               (unsigned long long)st.pressure_freed_mb,
               (unsigned long long)(st.drawable_wait_max_us/1000),
               (unsigned long long)st.pipe_cap,
               (unsigned long long)st.pass_desc_reuse,
               (unsigned long long)st.pass_desc_new,
               (unsigned long long)st.vtx_desc_hit,
               (unsigned long long)st.vtx_desc_miss,
               (unsigned long long)st.fn_kept_after_bake,
               (unsigned long long)st.seg_commits,
               (unsigned long long)st.seg_discards);
        /* phase414: 1.21 part2c (159 args) returned nil
         * every cycle (AC4LOG-FORMAT-NIL, counters absent);
         * 1.20 part2c (124 args) worked, other parts ~90.
         * Split 2c/2d at clrscan (91/94), same counters. */
        AC4Log(@"AC4CENSUS92 part=2c/9 /faultops%llu/isolate%llu/qkeys%llu/qskip%llu/stale%llu/perr%llu/csbind%llu/csph%llu/csenc%llu/cshit%llu/copybrk%llu v99=skip%llu/%llu dc%llu/%llumb/learn%llu/unlearn%llu passpix%llu quadpix%llu topps=%08llx:%llu,%08llx:%llu,%08llx:%llu,%08llx:%llu v100=storedc%llu/%llumb/learn%llu/unlearn%llu/waste%llu/%llumb stencildc%llu/%llumb/learn%llu/unlearn%llu depthdc%llu/%llumb/learn%llu/unlearn%llu bindplan%llu/%llu resrepl%llu vbres%llu efftex%llu samp%llu/%llu srv%llu/%llu csuav%llu/%llu rt%llu/%llu clearres%llu pipehash%llu/%llu effhash%llu/%llu guard%llu/%llu gshs%llu/%llu classmask%llu/%llu ovfbind%llu/%llu texread%llu/%llu pscensus%llu/%llu uavplan%llu/%llu vbplan%llu/%llu cbplan%llu/%llu fxplan%llu/%llu psoplan%llu/%llu guardplan%llu/%llu setres%llu/%llu effplan%llu/%llu csplan%llu/%llu cstail%llu/%llu ",
               (unsigned long long)st.fault_cb_ops,
               (unsigned long long)st.fault_isolate_level,
               (unsigned long long)st.quarantine_keys,
               (unsigned long long)st.quarantine_skips,
               (unsigned long long)st.poison_stale_ignored,
               (unsigned long long)st.present_cb_errors,
               (unsigned long long)st.cs_bind_calls,
               (unsigned long long)st.cs_ph_binds,
               (unsigned long long)st.cs_bind_encodes,
               (unsigned long long)st.cs_bind_hits,
               (unsigned long long)st.copy_break_skipped,
               (unsigned long long)st.skip_frames,
               (unsigned long long)st.skip_draws,
               (unsigned long long)st.dc_load_passes,
               (unsigned long long)(st.dc_load_bytes >> 20),
               (unsigned long long)st.dc_learned,
               (unsigned long long)st.dc_unlearned,
               (unsigned long long)(st.pass_pixels >> 20),
               (unsigned long long)(st.quad_pixels >> 20),
               (unsigned long long)st.ps_top_fnv[0],
               (unsigned long long)st.ps_top_mpix[0],
               (unsigned long long)st.ps_top_fnv[1],
               (unsigned long long)st.ps_top_mpix[1],
               (unsigned long long)st.ps_top_fnv[2],
               (unsigned long long)st.ps_top_mpix[2],
               (unsigned long long)st.ps_top_fnv[3],
               (unsigned long long)st.ps_top_mpix[3],
               (unsigned long long)st.store_dc_passes,
               (unsigned long long)(st.store_dc_bytes >> 20),
               (unsigned long long)st.store_learned,
               (unsigned long long)st.store_unlearned,
               (unsigned long long)st.store_waste_passes,
               (unsigned long long)(st.store_waste_bytes >> 20),
               (unsigned long long)st.stencil_dc_passes,
               (unsigned long long)(st.stencil_dc_bytes >> 20),
               (unsigned long long)st.stencil_learned,
               (unsigned long long)st.stencil_unlearned,
               (unsigned long long)st.depth_dc_passes,
               (unsigned long long)(st.depth_dc_bytes >> 20),
               (unsigned long long)st.depth_learned,
               (unsigned long long)st.depth_unlearned,
               (unsigned long long)st.bind_plan_skip,
               (unsigned long long)st.bind_plan_miss,
               (unsigned long long)st.res_replaces,
               (unsigned long long)st.vb_res_cache_hits,
               (unsigned long long)st.eff_tex_reuse,
               (unsigned long long)st.samp_res_cache_hits,
               (unsigned long long)st.samp_res_cache_miss,
               (unsigned long long)st.srv_res_cache_hits,
               (unsigned long long)st.srv_res_cache_miss,
               (unsigned long long)st.cs_uav_cache_hits,
               (unsigned long long)st.cs_uav_cache_miss,
               (unsigned long long)st.rt_res_cache_hits,
               (unsigned long long)st.rt_res_cache_miss,
               (unsigned long long)st.clear_res_cache_hits,
               (unsigned long long)st.pipe_hash_cache_hits,
               (unsigned long long)st.pipe_hash_cache_miss,
               (unsigned long long)st.eff_hash_cache_hits,
               (unsigned long long)st.eff_hash_cache_miss,
               (unsigned long long)st.guard_cache_hits,
               (unsigned long long)st.guard_cache_miss,
               (unsigned long long)st.gshs_cache_hits,
               (unsigned long long)st.gshs_cache_miss,
               (unsigned long long)st.class_mask_cache_hits,
               (unsigned long long)st.class_mask_cache_miss,
               (unsigned long long)st.ovf_bind_cache_hits,
               (unsigned long long)st.ovf_bind_cache_miss,
               (unsigned long long)st.tex_read_cache_hits,
               (unsigned long long)st.tex_read_cache_miss,
               (unsigned long long)st.ps_census_cache_hits,
               (unsigned long long)st.ps_census_cache_miss,
               (unsigned long long)st.uav_plan_skip,
               (unsigned long long)st.uav_plan_miss,
               (unsigned long long)st.vb_plan_skip,
               (unsigned long long)st.vb_plan_miss,
               (unsigned long long)st.cb_plan_skip,
               (unsigned long long)st.cb_plan_miss,
               (unsigned long long)st.fx_plan_skip,
               (unsigned long long)st.fx_plan_miss,
               (unsigned long long)st.pso_plan_skip,
               (unsigned long long)st.pso_plan_miss,
               (unsigned long long)st.guard_plan_skip,
               (unsigned long long)st.guard_plan_miss,
               (unsigned long long)st.set_res_skip,
               (unsigned long long)st.set_res_miss,
               (unsigned long long)st.eff_plan_skip,
               (unsigned long long)st.eff_plan_miss,
               (unsigned long long)st.cs_plan_skip,
               (unsigned long long)st.cs_plan_miss,
               (unsigned long long)st.cstail_plan_skip,
               (unsigned long long)st.cstail_plan_miss);
        AC4Log(@"AC4CENSUS92 part=2d/9 clrscan%llu/%llu csclrscan%llu/%llu qplan%llu/%llu vbmin%llu/%llu scenestate%llu/%llu effclr%llu/%llu sc19%llu/%llu laystate%llu/%llu ph1415%llu/%llu hz%llu/%llu cblatest%llu/%llu fxgen%llu/%llu shres%llu/%llu uavgen%llu/%llu psores%llu/%llu effgen%llu/%llu ibres%llu/%llu psogen%llu/%llu vbresnc%llu/%llu vbgen%llu/%llu guardgen%llu/%llu cbgen%llu/%llu scenegen%llu/%llu csgen%llu/%llu srvresnc%llu/%llu stripnc%llu/%llu striprng%llu/%llu csuavnc%llu/%llu fxresnc%llu/%llu csresnc%llu/%llu gshsnc%llu/%llu pass1nc%llu/%llu dcsignc%llu/%llu rtresnc%llu/%llu resrawnc%llu/%llu ensfnnc%llu/%llu clrkeync%llu/%llu submipnc%llu/%llu ctxrawnc%llu/%llu setfillnc%llu/%llu lazyfillnc%llu/%llu vbibfillnc%llu/%llu omuavnc%llu/%llu clromnc%llu/%llu sc19nc%llu/%llu omuavbindnc%llu/%llu cgennc%llu/%llu copyresnc%llu/%llu genmipnc%llu/%llu sampresnc%llu/%llu bpgen%llu/%llu reckey%llu/%llu pres391%llu/%llu/%llu src%llu/%llu/%llu/%llux%llu ibfront%llu/%llu phhit%llu faultdist%llu/top%llu/%016llx v101=ringbind%llu/segnew%llu noovren%llu/%llumb noovbacklag%llu v103=toppsidx%08llx:%lluk,%08llx:%lluk,%08llx:%lluk,%08llx:%lluk v104=ibhit%llu/ibmiss%llu/ibsaved%llu/skiptrig%llu/skipmap%llu v105=qtop%llu/qadd%llu/opwrap%llu v107=padbuf%llu/padsavedkb%llu v108=hold%llu/rel%llu v110=holdin%llu/framegpu%llu/tinycb%llu v111=clearpend%llu/skipcb%llu/reentry%llu/holdmax%llu ",
               (unsigned long long)st.clr_scan_skip,
               (unsigned long long)st.clr_scan_miss,
               (unsigned long long)st.cs_clr_scan_skip,
               (unsigned long long)st.cs_clr_scan_miss,
               (unsigned long long)st.q_plan_skip,
               (unsigned long long)st.q_plan_miss,
               (unsigned long long)st.vbmin_plan_skip,
               (unsigned long long)st.vbmin_plan_miss,
               (unsigned long long)st.scene_state_nocopy,
               (unsigned long long)st.scene_state_miss,
               (unsigned long long)st.eff_clr_plan_skip,
               (unsigned long long)st.eff_clr_plan_miss,
               (unsigned long long)st.sc19_plan_skip,
               (unsigned long long)st.sc19_plan_miss,
               (unsigned long long)st.layout_state_nocopy,
               (unsigned long long)st.layout_state_miss,
               (unsigned long long)st.ph1415_plan_skip,
               (unsigned long long)st.ph1415_plan_miss,
               (unsigned long long)st.hz_plan_skip,
               (unsigned long long)st.hz_plan_miss,
               (unsigned long long)st.cb_latest_nocopy,
               (unsigned long long)st.cb_latest_miss,
               (unsigned long long)st.fx_gen_skip,
               (unsigned long long)st.fx_gen_miss,
               (unsigned long long)st.sh_res_nocopy,
               (unsigned long long)st.sh_res_miss,
               (unsigned long long)st.uav_gen_skip,
               (unsigned long long)st.uav_gen_miss,
               (unsigned long long)st.pso_res_nocopy,
               (unsigned long long)st.pso_res_miss,
               (unsigned long long)st.eff_gen_skip,
               (unsigned long long)st.eff_gen_miss,
               (unsigned long long)st.ib_res_nocopy,
               (unsigned long long)st.ib_res_miss,
               (unsigned long long)st.pso_gen_skip,
               (unsigned long long)st.pso_gen_miss,
               (unsigned long long)st.vb_res_nocopy,
               (unsigned long long)st.vb_res_miss,
               (unsigned long long)st.vb_gen_skip,
               (unsigned long long)st.vb_gen_miss,
               (unsigned long long)st.guard_gen_skip,
               (unsigned long long)st.guard_gen_miss,
               (unsigned long long)st.cb_gen_skip,
               (unsigned long long)st.cb_gen_miss,
               (unsigned long long)st.scene_verdict_skip,
               (unsigned long long)st.scene_verdict_miss,
               (unsigned long long)st.cs_gen_skip,
               (unsigned long long)st.cs_gen_miss,
               (unsigned long long)st.srv_res_nocopy,
               (unsigned long long)st.srv_res_nocopy_miss,
               (unsigned long long)st.strip_nocopy,
               (unsigned long long)st.strip_nocopy_idx,
               (unsigned long long)st.strip_range_stack,
               (unsigned long long)st.strip_range_heap,
               (unsigned long long)st.cs_uav_res_nocopy,
               (unsigned long long)st.cs_uav_res_nocopy_miss,
               (unsigned long long)st.fx_res_nocopy,
               (unsigned long long)st.fx_res_nocopy_miss,
               (unsigned long long)st.cs_res_nocopy,
               (unsigned long long)st.cs_res_nocopy_miss,
               (unsigned long long)st.gshs_res_nocopy,
               (unsigned long long)st.gshs_res_nocopy_miss,
               (unsigned long long)st.pass_first_res_nocopy,
               (unsigned long long)st.pass_first_res_miss,
               (unsigned long long)st.dc_sig_res_nocopy,
               (unsigned long long)st.dc_sig_res_miss,
               (unsigned long long)st.rt_res_nocopy,
               (unsigned long long)st.rt_res_nocopy_miss,
               (unsigned long long)st.res_raw_nocopy,
               (unsigned long long)st.res_raw_owner,
               (unsigned long long)st.ensure_fn_nocopy,
               (unsigned long long)st.ensure_fn_miss,
               (unsigned long long)st.clear_key_nocopy,
               (unsigned long long)st.clear_key_miss,
               (unsigned long long)st.sub_mip_nocopy,
               (unsigned long long)st.sub_mip_miss,
               (unsigned long long)st.ctx_raw_nocopy,
               (unsigned long long)st.ctx_raw_miss,
               (unsigned long long)st.set_fill_nocopy,
               (unsigned long long)st.set_fill_miss,
               (unsigned long long)st.lazy_fill_nocopy,
               (unsigned long long)st.lazy_fill_miss,
               (unsigned long long)st.vb_ib_fill_nocopy,
               (unsigned long long)st.vb_ib_fill_miss,
               (unsigned long long)st.om_uav_res_nocopy,
               (unsigned long long)st.om_uav_res_miss,
               (unsigned long long)st.clr_om_res_nocopy,
               (unsigned long long)st.clr_om_res_miss,
               (unsigned long long)st.sc19_res_nocopy,
               (unsigned long long)st.sc19_res_miss,
               (unsigned long long)st.om_uav_bind_nocopy,
               (unsigned long long)st.om_uav_bind_miss,
               (unsigned long long)st.cgen_res_nocopy,
               (unsigned long long)st.cgen_res_miss,
               (unsigned long long)st.copy_res_nocopy,
               (unsigned long long)st.copy_res_miss,
               (unsigned long long)st.genmip_res_nocopy,
               (unsigned long long)st.genmip_res_miss,
               (unsigned long long)st.samp_res_nocopy,
               (unsigned long long)st.samp_res_miss,
               (unsigned long long)st.bp_gen_skip,
               (unsigned long long)st.bp_gen_miss,
               (unsigned long long)st.rec_key_cache_hits,
               (unsigned long long)st.rec_key_cache_miss,
               (unsigned long long)st.pres_src_logs,
               (unsigned long long)st.pres_src_changes,
               (unsigned long long)st.pres_src_torn_presents,
               (unsigned long long)st.pres_src_last_h,
               (unsigned long long)st.pres_src_last_uid,
               (unsigned long long)st.pres_src_last_fmt,
               (unsigned long long)st.pres_src_last_w,
               (unsigned long long)st.pres_src_last_hgt,
               (unsigned long long)st.ib_span_front_hits,
               (unsigned long long)st.ib_span_front_miss,
               (unsigned long long)st.ph_srv_cache_hits,
               (unsigned long long)st.fault_distinct,
               (unsigned long long)st.fault_top_repeat,
               (unsigned long long)st.fault_top_key,
               (unsigned long long)st.ring_bind_touches,
               (unsigned long long)st.ring_bind_seg_new,
               (unsigned long long)st.noov_rename_lag,
               (unsigned long long)(st.noov_rename_bytes >> 20),
               (unsigned long long)st.noov_backing_lag,
               (unsigned long long)st.ps_idx_top_fnv[0],
               (unsigned long long)st.ps_idx_top_k[0],
               (unsigned long long)st.ps_idx_top_fnv[1],
               (unsigned long long)st.ps_idx_top_k[1],
               (unsigned long long)st.ps_idx_top_fnv[2],
               (unsigned long long)st.ps_idx_top_k[2],
               (unsigned long long)st.ps_idx_top_fnv[3],
               (unsigned long long)st.ps_idx_top_k[3],
               (unsigned long long)st.ib_span_hit,
               (unsigned long long)st.ib_span_miss,
               (unsigned long long)st.ib_span_saved,
               (unsigned long long)st.skip_trig_disc,
               (unsigned long long)st.skip_map_bypass,
               (unsigned long long)st.qtop_hits,
               (unsigned long long)st.qtop_added,
               (unsigned long long)st.op_ring_wraps,
               (unsigned long long)st.pad_trim_buffers,
               (unsigned long long)st.pad_trim_saved_kb,
               (unsigned long long)st.skip_hold_frames,
               (unsigned long long)st.skip_hold_release,
               (unsigned long long)st.skip_hold_entries,
               (unsigned long long)st.frame_gpu_ms_last,
               (unsigned long long)st.tiny_cb_completions,
               (unsigned long long)st.skip_clear_pended,
               (unsigned long long)st.skip_cb_dropped,
               (unsigned long long)st.skip_hold_reentry,
               (unsigned long long)st.skip_hold_max);
        AC4Log(@"AC4CENSUS92 part=2e/9 swap415=load%llu/clear%llu/dc%llu blitdc%llu/nowrite%llu/faultnear%llu torndc%llu lastpasses%llu clrresnc%llu/%llu updresnc%llu/%llu missrawnc%llu/%llu tbrawnc%llu/%llu dcvnc%llu/%llu clrkeycache%llu/%llu attachnc%llu/%llu maprawnc%llu/%llu fxattnc%llu/%llu clspropnc%llu/%llu keypropnc%llu/%llu csfillnc%llu/%llu dsattnc%llu/%llu descpropnc%llu/%llu copyfmtnc%llu/%llu regionfmtnc%llu/%llu texpropnc%llu/%llu bufpropnc%llu/%llu texcreatenc%llu/%llu viewcreatenc%llu/%llu presnc%llu/%llu createrestnc%llu/%llu maprestnc%llu/%llu replaync%llu/%llu endencnc%llu/%llu commitcbnc%llu/%llu ensurenc%llu/%llu swapnc%llu/%llu statecrenc%llu/%llu releasenc%llu/%llu cmdrecnc%llu/%llu",
               (unsigned long long)st.swap415_pass_load,
               (unsigned long long)st.swap415_pass_clear,
               (unsigned long long)st.swap415_pass_dc,
               (unsigned long long)st.swap415_blit_dc,
               (unsigned long long)st.swap415_blit_nowrite,
               (unsigned long long)st.swap415_blit_faultnear,
               (unsigned long long)st.swap415_torn_dc,
               (unsigned long long)st.swap415_last_passes,
               (unsigned long long)st.clear_res_nocopy,
               (unsigned long long)st.clear_res_miss,
               (unsigned long long)st.upd_res_nocopy,
               (unsigned long long)st.upd_res_miss,
               (unsigned long long)st.miss_raw_nocopy,
               (unsigned long long)st.miss_raw_miss,
               (unsigned long long)st.tb_raw_nocopy,
               (unsigned long long)st.tb_raw_miss,
               (unsigned long long)st.dc_vcache_hits,
               (unsigned long long)st.dc_vcache_miss,
               (unsigned long long)st.clr_key_cache_hits,
               (unsigned long long)st.clr_key_cache_miss,
               (unsigned long long)st.attach_local_nocopy,
               (unsigned long long)st.attach_local_miss,
               (unsigned long long)st.map_raw_nocopy,
               (unsigned long long)st.map_raw_miss,
               (unsigned long long)st.fx_att_local_nocopy,
               (unsigned long long)st.fx_att_local_miss,
               (unsigned long long)st.cls_prop_local_nocopy,
               (unsigned long long)st.cls_prop_local_miss,
               (unsigned long long)st.key_prop_local_nocopy,
               (unsigned long long)st.key_prop_local_miss,
               (unsigned long long)st.cs_fill_nocopy,
               (unsigned long long)st.cs_fill_miss,
               (unsigned long long)st.ds_att_local_nocopy,
               (unsigned long long)st.ds_att_local_miss,
               (unsigned long long)st.desc_prop_local_nocopy,
               (unsigned long long)st.desc_prop_local_miss,
               (unsigned long long)st.copy_fmt_local_nocopy,
               (unsigned long long)st.copy_fmt_local_miss,
               (unsigned long long)st.region_fmt_local_nocopy,
               (unsigned long long)st.region_fmt_local_miss,
               (unsigned long long)st.tex_prop_local_nocopy,
               (unsigned long long)st.tex_prop_local_miss,
               (unsigned long long)st.buf_prop_local_nocopy,
               (unsigned long long)st.buf_prop_local_miss,
               (unsigned long long)st.tex_create_local_nocopy,
               (unsigned long long)st.tex_create_local_miss,
               (unsigned long long)st.view_create_local_nocopy,
               (unsigned long long)st.view_create_local_miss,
               (unsigned long long)st.present_local_nocopy,
               (unsigned long long)st.present_local_miss,
               (unsigned long long)st.create_rest_local_nocopy,
               (unsigned long long)st.create_rest_local_miss,
               (unsigned long long)st.map_rest_local_nocopy,
               (unsigned long long)st.map_rest_local_miss,
               (unsigned long long)st.replay_local_nocopy,
               (unsigned long long)st.replay_local_miss,
               (unsigned long long)st.endenc_local_nocopy,
               (unsigned long long)st.endenc_local_miss,
               (unsigned long long)st.commitcb_local_nocopy,
               (unsigned long long)st.commitcb_local_miss,
               (unsigned long long)st.ensure_local_nocopy,
               (unsigned long long)st.ensure_local_miss,
               (unsigned long long)st.swap_local_nocopy,
               (unsigned long long)st.swap_local_miss,
               (unsigned long long)st.statecre_local_nocopy,
               (unsigned long long)st.statecre_local_miss,
               (unsigned long long)st.release_local_nocopy,
               (unsigned long long)st.release_local_miss,
               (unsigned long long)st.cmdrec_local_nocopy,
               (unsigned long long)st.cmdrec_local_miss);
        AC4Log(@"AC4CENSUS92 part=2f/9 ctxnotenc%llu/%llu prebuildnc%llu/%llu bakeallnc%llu/%llu wgstatsnc%llu/%llu statearchnc%llu/%llu initcmdnc%llu/%llu clearflushnc%llu/%llu storetracknc%llu/%llu notescenenc%llu/%llu dispatchnc%llu/%llu ringallocnc%llu/%llu ringupdnc%llu/%llu resolveclearnc%llu/%llu bindcachenc%llu/%llu srvbindnc%llu/%llu lensfillnc%llu/%llu classbindnc%llu/%llu rescachenc%llu/%llu shmetanc%llu/%llu cblatestnc%llu/%llu evictarchnc%llu/%llu pressrcnc%llu/%llu maphotnc%llu/%llu wgcachenc%llu/%llu copyhotnc%llu/%llu psohotnc%llu/%llu preshotnc%llu/%llu drawhotnc%llu/%llu recordhotnc%llu/%llu guardhotnc%llu/%llu applystatenc%llu/%llu renderencnc%llu/%llu pipectxnc%llu/%llu replayhotnc%llu/%llu endenchotnc%llu/%llu commithotnc%llu/%llu",
               (unsigned long long)st.ctxnote_local_nocopy,
               (unsigned long long)st.ctxnote_local_miss,
               (unsigned long long)st.prebuild_local_nocopy,
               (unsigned long long)st.prebuild_local_miss,
               (unsigned long long)st.bakeall_local_nocopy,
               (unsigned long long)st.bakeall_local_miss,
               (unsigned long long)st.wgstats_local_nocopy,
               (unsigned long long)st.wgstats_local_miss,
               (unsigned long long)st.statearch_local_nocopy,
               (unsigned long long)st.statearch_local_miss,
               (unsigned long long)st.initcmd_local_nocopy,
               (unsigned long long)st.initcmd_local_miss,
               (unsigned long long)st.clearflush_local_nocopy,
               (unsigned long long)st.clearflush_local_miss,
               (unsigned long long)st.storetrack_local_nocopy,
               (unsigned long long)st.storetrack_local_miss,
               (unsigned long long)st.notescene_local_nocopy,
               (unsigned long long)st.notescene_local_miss,
               (unsigned long long)st.dispatch_local_nocopy,
               (unsigned long long)st.dispatch_local_miss,
               (unsigned long long)st.ringalloc_local_nocopy,
               (unsigned long long)st.ringalloc_local_miss,
               (unsigned long long)st.ringupd_local_nocopy,
               (unsigned long long)st.ringupd_local_miss,
               (unsigned long long)st.resolveclear_local_nocopy,
               (unsigned long long)st.resolveclear_local_miss,
               (unsigned long long)st.bindcache_local_nocopy,
               (unsigned long long)st.bindcache_local_miss,
               (unsigned long long)st.srvbind_local_nocopy,
               (unsigned long long)st.srvbind_local_miss,
               (unsigned long long)st.lensfill_local_nocopy,
               (unsigned long long)st.lensfill_local_miss,
               (unsigned long long)st.classbind_local_nocopy,
               (unsigned long long)st.classbind_local_miss,
               (unsigned long long)st.rescache_local_nocopy,
               (unsigned long long)st.rescache_local_miss,
               (unsigned long long)st.shmeta_local_nocopy,
               (unsigned long long)st.shmeta_local_miss,
               (unsigned long long)st.cblatest_local_nocopy,
               (unsigned long long)st.cblatest_local_miss,
               (unsigned long long)st.evictarch_local_nocopy,
               (unsigned long long)st.evictarch_local_miss,
               (unsigned long long)st.pressrc_local_nocopy,
               (unsigned long long)st.pressrc_local_miss,
               (unsigned long long)st.maphot_local_nocopy,
               (unsigned long long)st.maphot_local_miss,
               (unsigned long long)st.wgcache_local_nocopy,
               (unsigned long long)st.wgcache_local_miss,
               (unsigned long long)st.copyhot_local_nocopy,
               (unsigned long long)st.copyhot_local_miss,
               (unsigned long long)st.psohot_local_nocopy,
               (unsigned long long)st.psohot_local_miss,
               (unsigned long long)st.preshot_local_nocopy,
               (unsigned long long)st.preshot_local_miss,
               (unsigned long long)st.drawhot_local_nocopy,
               (unsigned long long)st.drawhot_local_miss,
               (unsigned long long)st.recordhot_local_nocopy,
               (unsigned long long)st.recordhot_local_miss,
               (unsigned long long)st.guardhot_local_nocopy,
               (unsigned long long)st.guardhot_local_miss,
               (unsigned long long)st.applystate_local_nocopy,
               (unsigned long long)st.applystate_local_miss,
               (unsigned long long)st.renderenc_local_nocopy,
               (unsigned long long)st.renderenc_local_miss,
               (unsigned long long)st.pipectx_local_nocopy,
               (unsigned long long)st.pipectx_local_miss,
               (unsigned long long)st.replayhot_local_nocopy,
               (unsigned long long)st.replayhot_local_miss,
               (unsigned long long)st.endenchot_local_nocopy,
               (unsigned long long)st.endenchot_local_miss,
               (unsigned long long)st.commithot_local_nocopy,
               (unsigned long long)st.commithot_local_miss);
        AC4Log(@"AC4CENSUS92 part=2g/9 fmt18hotnc%llu/%llu ensurecbhotnc%llu/%llu clearflushhotnc%llu/%llu genmipshotnc%llu/%llu prebuildhotnc%llu/%llu viewcreatehotnc%llu/%llu texcreatehotnc%llu/%llu layouthotnc%llu/%llu statehotnc%llu/%llu rthotnc%llu/%llu effrthotnc%llu/%llu renderdeschotnc%llu/%llu srvreshotnc%llu/%llu clearhotnc%llu/%llu buildallhotnc%llu/%llu reswalkhotnc%llu/%llu shaderhotnc%llu/%llu ctxhotnc%llu/%llu updwalkhotnc%llu/%llu anyclrnc%llu/%llu cbhandhotnc%llu/%llu fxplanhotnc%llu/%llu cstailhotnc%llu/%llu psoplanhotnc%llu/%llu preskiphotnc%llu/%llu drawscanhotnc%llu/%llu effplanhotnc%llu/%llu scenehotnc%llu/%llu guardplanhotnc%llu/%llu rencpasshotnc%llu/%llu applybchotnc%llu/%llu csphhotnc%llu/%llu drawplanhotnc%llu/%llu endencpasshotnc%llu/%llu cbcommithotnc%llu/%llu ensureflushhotnc%llu/%llu",
               (unsigned long long)st.fmt18hot_local_nocopy,
               (unsigned long long)st.fmt18hot_local_miss,
               (unsigned long long)st.ensurecbhot_local_nocopy,
               (unsigned long long)st.ensurecbhot_local_miss,
               (unsigned long long)st.clearflushhot_local_nocopy,
               (unsigned long long)st.clearflushhot_local_miss,
               (unsigned long long)st.genmipshot_local_nocopy,
               (unsigned long long)st.genmipshot_local_miss,
               (unsigned long long)st.prebuildhot_local_nocopy,
               (unsigned long long)st.prebuildhot_local_miss,
               (unsigned long long)st.viewcreatehot_local_nocopy,
               (unsigned long long)st.viewcreatehot_local_miss,
               (unsigned long long)st.texcreatehot_local_nocopy,
               (unsigned long long)st.texcreatehot_local_miss,
               (unsigned long long)st.layouthot_local_nocopy,
               (unsigned long long)st.layouthot_local_miss,
               (unsigned long long)st.statehot_local_nocopy,
               (unsigned long long)st.statehot_local_miss,
               (unsigned long long)st.rthot_local_nocopy,
               (unsigned long long)st.rthot_local_miss,
               (unsigned long long)st.effrthot_local_nocopy,
               (unsigned long long)st.effrthot_local_miss,
               (unsigned long long)st.renderdeschot_local_nocopy,
               (unsigned long long)st.renderdeschot_local_miss,
               (unsigned long long)st.srvreshot_local_nocopy,
               (unsigned long long)st.srvreshot_local_miss,
               (unsigned long long)st.clearhot_local_nocopy,
               (unsigned long long)st.clearhot_local_miss,
               (unsigned long long)st.buildallhot_local_nocopy,
               (unsigned long long)st.buildallhot_local_miss,
               (unsigned long long)st.reswalkhot_local_nocopy,
               (unsigned long long)st.reswalkhot_local_miss,
               (unsigned long long)st.shaderhot_local_nocopy,
               (unsigned long long)st.shaderhot_local_miss,
               (unsigned long long)st.ctxhot_local_nocopy,
               (unsigned long long)st.ctxhot_local_miss,
               (unsigned long long)st.updwalkhot_local_nocopy,
               (unsigned long long)st.updwalkhot_local_miss,
               (unsigned long long)st.anyclr_cache_nocopy,
               (unsigned long long)st.anyclr_cache_miss,
               (unsigned long long)st.cbhandhot_local_nocopy,
               (unsigned long long)st.cbhandhot_local_miss,
               (unsigned long long)st.fxplanhot_local_nocopy,
               (unsigned long long)st.fxplanhot_local_miss,
               (unsigned long long)st.cstailhot_local_nocopy,
               (unsigned long long)st.cstailhot_local_miss,
               (unsigned long long)st.psoplanhot_local_nocopy,
               (unsigned long long)st.psoplanhot_local_miss,
               (unsigned long long)st.preskiphot_local_nocopy,
               (unsigned long long)st.preskiphot_local_miss,
               (unsigned long long)st.drawscanhot_local_nocopy,
               (unsigned long long)st.drawscanhot_local_miss,
               (unsigned long long)st.effplanhot_local_nocopy,
               (unsigned long long)st.effplanhot_local_miss,
               (unsigned long long)st.scenehot_local_nocopy,
               (unsigned long long)st.scenehot_local_miss,
               (unsigned long long)st.guardplanhot_local_nocopy,
               (unsigned long long)st.guardplanhot_local_miss,
               (unsigned long long)st.rencpasshot_local_nocopy,
               (unsigned long long)st.rencpasshot_local_miss,
               (unsigned long long)st.applybchot_local_nocopy,
               (unsigned long long)st.applybchot_local_miss,
               (unsigned long long)st.csphhot_local_nocopy,
               (unsigned long long)st.csphhot_local_miss,
               (unsigned long long)st.drawplanhot_local_nocopy,
               (unsigned long long)st.drawplanhot_local_miss,
               (unsigned long long)st.endencpasshot_local_nocopy,
               (unsigned long long)st.endencpasshot_local_miss,
               (unsigned long long)st.cbcommithot_local_nocopy,
               (unsigned long long)st.cbcommithot_local_miss,
               (unsigned long long)st.ensureflushhot_local_nocopy,
               (unsigned long long)st.ensureflushhot_local_miss);
        AC4Log(@"AC4CENSUS92 part=2h/9 presdirtyhotnc%llu/%llu ringalloc2hotnc%llu/%llu effclrhotnc%llu/%llu ccbindhotnc%llu/%llu csplanhotnc%llu/%llu dispatchhot2nc%llu/%llu applyhot2nc%llu/%llu recipehotnc%llu/%llu shmetahotnc%llu/%llu statshotnc%llu/%llu pipectx2hotnc%llu/%llu guard2hotnc%llu/%llu texcreate2hotnc%llu/%llu endcommit2hotnc%llu/%llu drawnotehotnc%llu/%llu renc2hotnc%llu/%llu pipecreatehotnc%llu/%llu pressrc2hotnc%llu/%llu wholegamehotnc%llu/%llu relmaphotnc%llu/%llu ensurecb2hotnc%llu/%llu pres2hot%llu/%llu reslookuphotnc%llu/%llu initshuthot%llu/%llu ringbind2hot%llu/%llu prebuild2hot%llu/%llu reckeyhotnc%llu/%llu statecachehotnc%llu/%llu pipearchivehotnc%llu/%llu clear2hotnc%llu/%llu tex13dstatehotnc%llu/%llu unmaphotnc%llu/%llu texreadhotnc%llu/%llu passphhotnc%llu/%llu ccupdhotnc%llu/%llu tailbindhotnc%llu/%llu",
               (unsigned long long)st.presdirtyhot_local_nocopy,
               (unsigned long long)st.presdirtyhot_local_miss,
               (unsigned long long)st.ringalloc2hot_local_nocopy,
               (unsigned long long)st.ringalloc2hot_local_miss,
               (unsigned long long)st.effclrhot_local_nocopy,
               (unsigned long long)st.effclrhot_local_miss,
               (unsigned long long)st.ccbindhot_local_nocopy,
               (unsigned long long)st.ccbindhot_local_miss,
               (unsigned long long)st.csplanhot_local_nocopy,
               (unsigned long long)st.csplanhot_local_miss,
               (unsigned long long)st.dispatchhot2_local_nocopy,
               (unsigned long long)st.dispatchhot2_local_miss,
               (unsigned long long)st.applyhot2_local_nocopy,
               (unsigned long long)st.applyhot2_local_miss,
               (unsigned long long)st.recipehot_local_nocopy,
               (unsigned long long)st.recipehot_local_miss,
               (unsigned long long)st.shmetahot_local_nocopy,
               (unsigned long long)st.shmetahot_local_miss,
               (unsigned long long)st.statshot_local_nocopy,
               (unsigned long long)st.statshot_local_miss,
               (unsigned long long)st.pipectx2hot_local_nocopy,
               (unsigned long long)st.pipectx2hot_local_miss,
               (unsigned long long)st.guard2hot_local_nocopy,
               (unsigned long long)st.guard2hot_local_miss,
               (unsigned long long)st.texcreate2hot_local_nocopy,
               (unsigned long long)st.texcreate2hot_local_miss,
               (unsigned long long)st.endcommit2hot_local_nocopy,
               (unsigned long long)st.endcommit2hot_local_miss,
               (unsigned long long)st.drawnotehot_local_nocopy,
               (unsigned long long)st.drawnotehot_local_miss,
               (unsigned long long)st.renc2hot_local_nocopy,
               (unsigned long long)st.renc2hot_local_miss,
               (unsigned long long)st.pipecreatehot_local_nocopy,
               (unsigned long long)st.pipecreatehot_local_miss,
               (unsigned long long)st.pressrc2hot_local_nocopy,
               (unsigned long long)st.pressrc2hot_local_miss,
               (unsigned long long)st.wholegamehot_local_nocopy,
               (unsigned long long)st.wholegamehot_local_miss,
               (unsigned long long)st.relmaphot_local_nocopy,
               (unsigned long long)st.relmaphot_local_miss,
               (unsigned long long)st.ensurecb2hot_local_nocopy,
               (unsigned long long)st.ensurecb2hot_local_miss,
               (unsigned long long)st.pres2hot_local_nocopy,
               (unsigned long long)st.pres2hot_local_miss,
               (unsigned long long)st.reslookuphot_local_nocopy,
               (unsigned long long)st.reslookuphot_local_miss,
               (unsigned long long)st.initshuthot_local_nocopy,
               (unsigned long long)st.initshuthot_local_miss,
               (unsigned long long)st.ringbind2hot_local_nocopy,
               (unsigned long long)st.ringbind2hot_local_miss,
               (unsigned long long)st.prebuild2hot_local_nocopy,
               (unsigned long long)st.prebuild2hot_local_miss,
               (unsigned long long)st.reckeyhot_local_nocopy,
               (unsigned long long)st.reckeyhot_local_miss,
               (unsigned long long)st.statecachehot_local_nocopy,
               (unsigned long long)st.statecachehot_local_miss,
               (unsigned long long)st.pipearchivehot_local_nocopy,
               (unsigned long long)st.pipearchivehot_local_miss,
               (unsigned long long)st.clear2hot_local_nocopy,
               (unsigned long long)st.clear2hot_local_miss,
               (unsigned long long)st.tex13dstatehot_local_nocopy,
               (unsigned long long)st.tex13dstatehot_local_miss,
               (unsigned long long)st.unmaphot_local_nocopy,
               (unsigned long long)st.unmaphot_local_miss,
               (unsigned long long)st.texreadhot_local_nocopy,
               (unsigned long long)st.texreadhot_local_miss,
               (unsigned long long)st.passphhot_local_nocopy,
               (unsigned long long)st.passphhot_local_miss,
               (unsigned long long)st.ccupdhot_local_nocopy,
               (unsigned long long)st.ccupdhot_local_miss,
               (unsigned long long)st.tailbindhot_local_nocopy,
               (unsigned long long)st.tailbindhot_local_miss);
AC4Log(@"AC4CENSUS92 part=2i/9 census2gsplitnc%llu/%llu copyreshotnc%llu/%llu ctxwraphotnc%llu/%llu lookup2hotnc%llu/%llu rawownhotnc%llu/%llu srvuavhotnc%llu/%llu classlenshotnc%llu/%llu lastghotnc%llu/%llu cmdreservehotnc%llu/%llu ctxsethotnc%llu/%llu cbhandlerhotnc%llu/%llu vecassignhotnc%llu/%llu statemvhotnc%llu/%llu recipemvhotnc%llu/%llu shaderloadhotnc%llu/%llu shmetapubhotnc%llu/%llu shparsehotnc%llu/%llu buildidenthotnc%llu/%llu archstathotnc%llu/%llu classscanboundhotnc%llu/%llu progwritehotnc%llu/%llu buildpathhotnc%llu/%llu shnamehotnc%llu/%llu wgindexhotnc%llu/%llu shpathhotnc%llu/%llu recipebulkhotnc%llu/%llu bakeloghotnc%llu/%llu recloadbulkhotnc%llu/%llu dedupehashhotnc%llu/%llu archskiphotnc%llu/%llu buildnamehotnc%llu/%llu progtmphotnc%llu/%llu recipeemplacehotnc%llu/%llu rdefhotnc%llu/%llu slotnamehotnc%llu/%llu slotparsehotnc%llu/%llu readfilehotnc%llu/%llu census2hsplitnc%llu/%llu tgparsehotnc%llu/%llu buildsuffixhotnc%llu/%llu wgfilehotnc%llu/%llu progreadhotnc%llu/%llu identfnvhotnc%llu/%llu",
               (unsigned long long)st.census2gsplit_local_nocopy,
               (unsigned long long)st.census2gsplit_local_miss,
               (unsigned long long)st.copyreshot_local_nocopy,
               (unsigned long long)st.copyreshot_local_miss,
               (unsigned long long)st.ctxwraphot_local_nocopy,
               (unsigned long long)st.ctxwraphot_local_miss,
               (unsigned long long)st.lookup2hot_local_nocopy,
               (unsigned long long)st.lookup2hot_local_miss,
               (unsigned long long)st.rawownhot_local_nocopy,
               (unsigned long long)st.rawownhot_local_miss,
               (unsigned long long)st.srvuavhot_local_nocopy,
               (unsigned long long)st.srvuavhot_local_miss,
               (unsigned long long)st.classlenshot_local_nocopy,
               (unsigned long long)st.classlenshot_local_miss,
               (unsigned long long)st.lastghot_local_nocopy,
               (unsigned long long)st.lastghot_local_miss,
               (unsigned long long)st.cmdreservehot_local_nocopy,
               (unsigned long long)st.cmdreservehot_local_miss,
               (unsigned long long)st.ctxsethot_local_nocopy,
               (unsigned long long)st.ctxsethot_local_miss,
               (unsigned long long)st.cbhandlerhot_local_nocopy,
               (unsigned long long)st.cbhandlerhot_local_miss,
               (unsigned long long)st.vecassignhot_local_nocopy,
               (unsigned long long)st.vecassignhot_local_miss,
               (unsigned long long)st.statemvhot_local_nocopy,
               (unsigned long long)st.statemvhot_local_miss,
               (unsigned long long)st.recipemvhot_local_nocopy,
               (unsigned long long)st.recipemvhot_local_miss,
               (unsigned long long)st.shaderloadhot_local_nocopy,
               (unsigned long long)st.shaderloadhot_local_miss,
               (unsigned long long)st.shmetapubhot_local_nocopy,
               (unsigned long long)st.shmetapubhot_local_miss,
               (unsigned long long)st.shparsehot_local_nocopy,
               (unsigned long long)st.shparsehot_local_miss,
               (unsigned long long)st.buildidenthot_local_nocopy,
               (unsigned long long)st.buildidenthot_local_miss,
               (unsigned long long)st.archstathot_local_nocopy,
               (unsigned long long)st.archstathot_local_miss,
               (unsigned long long)st.classscanboundhot_local_nocopy,
               (unsigned long long)st.classscanboundhot_local_miss,
               (unsigned long long)st.progwritehot_local_nocopy,
               (unsigned long long)st.progwritehot_local_miss,
               (unsigned long long)st.buildpathhot_local_nocopy,
               (unsigned long long)st.buildpathhot_local_miss,
               (unsigned long long)st.shnamehot_local_nocopy,
               (unsigned long long)st.shnamehot_local_miss,
               (unsigned long long)st.wgindexhot_local_nocopy,
               (unsigned long long)st.wgindexhot_local_miss,
               (unsigned long long)st.shpathhot_local_nocopy,
               (unsigned long long)st.shpathhot_local_miss,
               (unsigned long long)st.recipebulkhot_local_nocopy,
               (unsigned long long)st.recipebulkhot_local_miss,
               (unsigned long long)st.bakeloghot_local_nocopy,
               (unsigned long long)st.bakeloghot_local_miss,
               (unsigned long long)st.recloadbulkhot_local_nocopy,
               (unsigned long long)st.recloadbulkhot_local_miss,
               (unsigned long long)st.dedupehashhot_local_nocopy,
               (unsigned long long)st.dedupehashhot_local_miss,
               (unsigned long long)st.archskiphot_local_nocopy,
               (unsigned long long)st.archskiphot_local_miss,
               (unsigned long long)st.buildnamehot_local_nocopy,
               (unsigned long long)st.buildnamehot_local_miss,
               (unsigned long long)st.progtmphot_local_nocopy,
               (unsigned long long)st.progtmphot_local_miss,
               (unsigned long long)st.recipeemplacehot_local_nocopy,
               (unsigned long long)st.recipeemplacehot_local_miss,
               (unsigned long long)st.rdefhot_local_nocopy,
               (unsigned long long)st.rdefhot_local_miss,
               (unsigned long long)st.slotnamehot_local_nocopy,
               (unsigned long long)st.slotnamehot_local_miss,
               (unsigned long long)st.slotparsehot_local_nocopy,
               (unsigned long long)st.slotparsehot_local_miss,
               (unsigned long long)st.readfilehot_local_nocopy,
               (unsigned long long)st.readfilehot_local_miss,
               (unsigned long long)st.census2hsplit_local_nocopy,
               (unsigned long long)st.census2hsplit_local_miss,
               (unsigned long long)st.tgparsehot_local_nocopy,
               (unsigned long long)st.tgparsehot_local_miss,
               (unsigned long long)st.buildsuffixhot_local_nocopy,
               (unsigned long long)st.buildsuffixhot_local_miss,
               (unsigned long long)st.wgfilehot_local_nocopy,
               (unsigned long long)st.wgfilehot_local_miss,
               (unsigned long long)st.progreadhot_local_nocopy,
               (unsigned long long)st.progreadhot_local_miss,
               (unsigned long long)st.identfnvhot_local_nocopy,
               (unsigned long long)st.identfnvhot_local_miss);
        AC4Log(@"AC4CENSUS92 part=3/9 content=clearW%llu/B%llu/K%llu dbias%llu strip_cut%llu/%llu "
               "adj_skip%llu depth_copy%llu srgb_bc%llu "
               "ctrl2=pad%llu/%llu conn%d btn%04x trig%u/%u supp%d "
               "conf%d clears%llu/%d clamp%llu gc%d thermal%ld "
               "fpscap%ld "
               "build=arch_mb%llu add_ok%llu ser_ms%llu ser_skip%llu "
               "fncomp%llu/%llums build_ms%llu prebuild_ms%llu "
               "recipes_exact_total%llu dupes%llu cmp_lod%llu "
               "gs_fb%llu/%08x hsds_fb%llu/%08x "
               "runtime=thr%llu prio%llu/%llu cs%llu cont%llu "
               "cs_wait_ms%llu coal%llu realloc_ip%llu wake%llu "
               "rdh%llu/%llu/%llu/%llu forge_rd%llu pck%lluMB/%llu "
               "gfsdk%llu frag%llu/%lluMB "
               "pass13=e%llu/1%llu/2_8%llu/9_64%llu/65p%llu "
               "clear_only%llu cds%llu cnods%llu fb%llu msaa%llu "
               "ds_atlas%llu/%llu/%llu ds_small%llu "
               "quad%llu post_quad%llu "
               "rtsz=%llu/%llu/%llu/%llu/%llu "
               "dontcare_cand=%llu/%lluMB "
               "red=pso%llu/depth%llu/raster%llu/bvs%llu "
               "bind%llu/%llu/%llu ",
               (unsigned long long)st.clear_white,
               (unsigned long long)st.clear_blue,
               (unsigned long long)st.clear_black,
               (unsigned long long)st.depth_bias_draws,
               (unsigned long long)st.strip_cut_draws,
               (unsigned long long)st.strip_cut_splits,
               (unsigned long long)st.adj_patch_skipped,
               (unsigned long long)st.depth_copies,
               (unsigned long long)st.srgb_bc_creates,
               (unsigned long long)inp.pad_fills,
               (unsigned long long)inp.pad_nonzero,
               inp.pad_connected,
               (unsigned)inp.pad_buttons,
               (unsigned)inp.pad_lt,
               (unsigned)inp.pad_rt,
               AC4Input.shared.suppressedCount,
               AC4Input.shared.confirmCount,
               (unsigned long long)inp.clears,
               AC4Input.shared.clearCount,
               (unsigned long long)inp.mouse_clamps,
               AC4Input.shared.controllerConnected?1:0,
               (long)NSProcessInfo.processInfo.thermalState,
               (long)AC4Settings.shared.fpsCap,
               (unsigned long long)(st.archive_bytes>>20),
               (unsigned long long)st.arch_add_ok,
               (unsigned long long)(st.archive_serialize_us/1000),
               (unsigned long long)st.archive_serialize_skipped,
               (unsigned long long)st.fn_compile_n,
               (unsigned long long)(st.fn_compile_us/1000),
               (unsigned long long)(st.build_shaders_us/1000),
               (unsigned long long)(st.prebuild_recipes_us/1000),
               (unsigned long long)st.recipes_exact_total,
               (unsigned long long)st.recipes_dupes,
               (unsigned long long)st.cmp_sampler_lodmax_gt0,
               (unsigned long long)st.gs_fallback_draws,
               st.first_gs_fnv,
               (unsigned long long)st.hs_ds_fallback_draws,
               st.first_hs_ds_fnv,
               (unsigned long long)io.thr_created,
               (unsigned long long)io.thr_prio_hi,
               (unsigned long long)io.thr_prio_lo,
               (unsigned long long)io.cs_enter,
               (unsigned long long)io.cs_contended,
               (unsigned long long)(io.cs_wait_us/1000),
               (unsigned long long)io.heap_coalesce,
               (unsigned long long)io.realloc_inplace,
               (unsigned long long)io.wait_polls,
               (unsigned long long)io.read_hist_4k,
               (unsigned long long)io.read_hist_64k,
               (unsigned long long)io.read_hist_256k,
               (unsigned long long)io.read_hist_big,
               (unsigned long long)io.forge_read_calls,
               (unsigned long long)(io.pck_read_bytes>>20),
               (unsigned long long)io.pck_read_calls,
               (unsigned long long)bk.gfsdk_calls,
               (unsigned long long)(ar.heap_free>>20),
               (unsigned long long)(ar.heap_largest_free>>20),
               (unsigned long long)st.pass_empty,
               (unsigned long long)st.pass_1draw,
               (unsigned long long)st.pass_2_8,
               (unsigned long long)st.pass_9_64,
               (unsigned long long)st.pass_65p,
               (unsigned long long)st.pass_clear_only,
               (unsigned long long)st.pass_color_ds,
               (unsigned long long)st.pass_color_nods,
               (unsigned long long)st.pass_fallback,
               (unsigned long long)st.pass_msaa,
               (unsigned long long)st.ds_only_atlas,
               (unsigned long long)st.ds_only_atlas_draws,
               (unsigned long long)st.ds_only_atlas_indices,
               (unsigned long long)st.ds_only_small,
               (unsigned long long)st.quad_draws,
               (unsigned long long)st.post_quad_passes,
               (unsigned long long)st.rt_le256,
               (unsigned long long)st.rt_le512,
               (unsigned long long)st.rt_le1024,
               (unsigned long long)st.rt_le2048,
               (unsigned long long)st.rt_gt2048,
               (unsigned long long)st.dontcare_cand_passes,
               (unsigned long long)(st.dontcare_cand_bytes>>20),
               (unsigned long long)st.red_pso,
               (unsigned long long)st.red_depth,
               (unsigned long long)st.red_raster,
               (unsigned long long)st.red_blend_vp_sc,
               (unsigned long long)st.red_bind_buf,
               (unsigned long long)st.red_bind_tex,
               (unsigned long long)st.red_bind_samp);
        AC4Log(@"AC4CENSUS92 part=4/9 smask=chg%llu/red%llu/nonfull%llu/zero%llu "
               "ibcache=%llu/%llu "
               "geo14=verts%llu inst%llu/%llu zero%llu "
               "topo%llu/%llu/%llu/%llu/%llu "
               "strip_clean%llu/%llu huge%llu "
               "dyn_vb%llu dyn_ib%llu dyn_big%llu "
               "map_rd%llu map_noov%llu map_wr%llu "
               "ring_mb%llu segsw%llu "
               "upd_buf%llu/%lluMB ren%llu back%llu "
               "upd_tex%llu/%lluMB texmap%llu/%lluMB direct%llu "
               "texcr=s%llu/%lluMB rt%llu/%lluMB dyn%llu "
               "mipchain%llu/%llu samp=bias%llu aniso%llu cmp%llu "
               "rescache%llu "
               "audio15=pck%llu/%llu/%lluMB bnk%llu/%lluMB "
               "dlc%llu/%llu/%lluMB snd%llu/%llu "
               "find%llu/%llu/%llu wildrej%llu dedup%llu "
               "binkau_trk%llu setvol%llu sndtrk%llu sndsys%llu "
               "xau%llu spk%llu volm%llu "
               "uplay=save%llu/%llu/%llu/%llu/%llu/%llu/%llu "
               "ach%llu/%llu owned%llu persist%llu loaded%llu "
               "au_voice%llu/%llu/%llu chanvol%llu matrix%llu "
               "stored%llu live_src%u live_mast%u ",
               (unsigned long long)st.sample_mask_changes,
               (unsigned long long)st.sample_mask_redundant,
               (unsigned long long)st.sample_mask_nonfull,
               (unsigned long long)st.sample_mask_zero,
               (unsigned long long)st.ib_cache_hits,
               (unsigned long long)st.ib_cache_misses,
               (unsigned long long)st.geo_verts,
               (unsigned long long)st.geo_instances,
               (unsigned long long)st.geo_instanced,
               (unsigned long long)st.geo_zero,
               (unsigned long long)st.topo_point,
               (unsigned long long)st.topo_line,
               (unsigned long long)st.topo_strip,
               (unsigned long long)st.topo_tri,
               (unsigned long long)st.topo_other,
               (unsigned long long)st.strip_scan_clean,
               (unsigned long long)st.strip_scan_indices,
               (unsigned long long)st.strip_huge,
               (unsigned long long)st.dyn_discard_vb,
               (unsigned long long)st.dyn_discard_ib,
               (unsigned long long)st.dyn_discard_big,
               (unsigned long long)st.map_read,
               (unsigned long long)st.map_nooverwrite,
               (unsigned long long)st.map_write,
               (unsigned long long)(st.ring_alloc_bytes>>20),
               (unsigned long long)st.ring_seg_switches,
               (unsigned long long)st.upd_buf,
               (unsigned long long)(st.upd_buf_bytes>>20),
               (unsigned long long)st.upd_rename,
               (unsigned long long)st.upd_backing,
               (unsigned long long)st.upd_tex,
               (unsigned long long)(st.upd_tex_bytes>>20),
               (unsigned long long)st.tex_map,
               (unsigned long long)(st.tex_map_bytes>>20),
               (unsigned long long)st.tex_map_direct,
               (unsigned long long)st.tex_create_sampled,
               (unsigned long long)(st.tex_create_sampled_bytes>>20),
               (unsigned long long)st.tex_create_rt_ds,
               (unsigned long long)(st.tex_create_rt_ds_bytes>>20),
               (unsigned long long)st.tex_create_dynamic,
               (unsigned long long)st.tex_mipchain_sampled,
               (unsigned long long)st.tex_single_mip_sampled,
               (unsigned long long)st.sampler_lod_bias,
               (unsigned long long)st.sampler_aniso,
               (unsigned long long)st.sampler_cmp_create,
               (unsigned long long)st.res_cache_hits,
               (unsigned long long)io.pck_opens,
               (unsigned long long)io.pck_open_fails,
               (unsigned long long)(io.pck_read_bytes>>20),
               (unsigned long long)io.bnk_opens,
               (unsigned long long)(io.bnk_read_bytes>>20),
               (unsigned long long)io.dlc_opens,
               (unsigned long long)io.dlc_open_fails,
               (unsigned long long)(io.dlc_read_bytes>>20),
               (unsigned long long)io.sound_opens,
               (unsigned long long)io.sound_open_fails,
               (unsigned long long)io.find_calls,
               (unsigned long long)io.find_save_entries,
               (unsigned long long)io.find_game_entries,
               (unsigned long long)io.find_wild_dir_rejected,
               (unsigned long long)io.find_deduped,
               (unsigned long long)bk.bink_audio_tracks,
               (unsigned long long)bk.bink_setvolume,
               (unsigned long long)bk.bink_soundtrack,
               (unsigned long long)bk.bink_soundsystem,
               (unsigned long long)bk.bink_openxaudio2,
               (unsigned long long)bk.bink_speaker_vol,
               (unsigned long long)bk.bink_last_volume_milli,
               (unsigned long long)bk.uplay_save_open,
               (unsigned long long)bk.uplay_save_close,
               (unsigned long long)bk.uplay_save_reads,
               (unsigned long long)bk.uplay_save_writes,
               (unsigned long long)bk.uplay_save_setname,
               (unsigned long long)bk.uplay_save_remove,
               (unsigned long long)bk.uplay_save_getsavegames,
               (unsigned long long)bk.uplay_ach_get,
               (unsigned long long)bk.uplay_ach_earn,
               (unsigned long long)bk.uplay_isowned,
               (unsigned long long)bk.uplay_persisted,
               (unsigned long long)bk.uplay_loaded,
               (unsigned long long)au.voices_created,
               (unsigned long long)au.voices_destroyed,
               (unsigned long long)au.voices_reused,
               (unsigned long long)au.channel_vol_calls,
               (unsigned long long)au.matrix_calls,
               (unsigned long long)au.stored_not_applied_calls,
               au.live_source_voices,
               au.live_mastering_voices);
        AC4Log(@"AC4CENSUS92 part=5/9 scene16=water%llu/%llu clutter%llu/%llu "
               "particle%llu/%llu reflect%llu/%llu "
               "gbuffer%llu/%llu terrain%llu/%llu "
               "psout%llu/%llu/%llu mrtmis%llu/%llu "
               "sz%llu/%llu/%llu/%llu inst%llu/%llu/%llu "
               "cull%llu/%llu/%llu depthnw%llu depthoff%llu "
               "blend%llu minlod%llu/%llu/%llu "
               "unfwd%llu/%llu/%llu/%llu/%llu/%llu "
               "glow_env%llu tex%llu shadow%llu refl%llu apex%llu "
               "cs17=fog%llu/%lluk rain%llu/%lluk ssr%llu blur%llu "
               "dd%llu shadow%llu other%llu/%lluk grp%llu thr%lluk "
               "tg%llu/%llu/%llu/%llu zero%llu clamp%llu shrink%llu "
               "barrier%llu/%llu uavt%llu uavb%llu srvb%llu "
               "lensclamp%llu bufinfo%llu initcnt%llu "
               "tex18=bc%llu/%llu/%llu/%llu/%llu/%llu/%llu "
               "bctypeless%llu srgbview%llu blk%llu/%llu unk%llu "
               "genmips%llu/%llu/%llu srgb%llu subset%llu ",
               (unsigned long long)st.cls_water_draws,
               (unsigned long long)(st.cls_water_indices>>10),
               (unsigned long long)st.cls_clutter_draws,
               (unsigned long long)(st.cls_clutter_indices>>10),
               (unsigned long long)st.cls_particle_draws,
               (unsigned long long)(st.cls_particle_indices>>10),
               (unsigned long long)st.cls_reflect_draws,
               (unsigned long long)(st.cls_reflect_indices>>10),
               (unsigned long long)st.cls_gbuffer_draws,
               (unsigned long long)(st.cls_gbuffer_indices>>10),
               (unsigned long long)st.cls_terrain_draws,
               (unsigned long long)(st.cls_terrain_indices>>10),
               (unsigned long long)st.ps_out1_draws,
               (unsigned long long)st.ps_out2_draws,
               (unsigned long long)st.ps_out34_draws,
               (unsigned long long)st.mrt_mismatch_draws,
               (unsigned long long)st.mrt_mismatch_fallback,
               (unsigned long long)st.draw_sz_le100,
               (unsigned long long)st.draw_sz_le1k,
               (unsigned long long)st.draw_sz_le10k,
               (unsigned long long)st.draw_sz_big,
               (unsigned long long)st.inst_2_16,
               (unsigned long long)st.inst_17_256,
               (unsigned long long)st.inst_big,
               (unsigned long long)st.cull_none_draws,
               (unsigned long long)st.cull_front_draws,
               (unsigned long long)st.cull_back_draws,
               (unsigned long long)st.depth_nowrite_draws,
               (unsigned long long)st.depth_off_draws,
               (unsigned long long)st.blend_on_draws,
               (unsigned long long)st.minlod_set,
               (unsigned long long)st.minlod_nonzero,
               (unsigned long long)st.minlod_get,
               (unsigned long long)st.unfwd_draw_auto,
               (unsigned long long)st.unfwd_draw_indirect,
               (unsigned long long)st.unfwd_dispatch_indirect,
               (unsigned long long)st.unfwd_so_targets,
               (unsigned long long)st.unfwd_copy_structure,
               (unsigned long long)st.unfwd_predication,
               (unsigned long long)io.guest_low_key_reads[1],
               (unsigned long long)io.guest_low_key_reads[2],
               (unsigned long long)io.guest_low_key_reads[3],
               (unsigned long long)io.guest_low_key_reads[4],
               (unsigned long long)io.guest_low_key_reads[9],
               (unsigned long long)st.cs_fog_disp,
               (unsigned long long)(st.cs_fog_threads>>10),
               (unsigned long long)st.cs_rain_disp,
               (unsigned long long)(st.cs_rain_threads>>10),
               (unsigned long long)st.cs_ssr_disp,
               (unsigned long long)st.cs_blur_disp,
               (unsigned long long)st.cs_depthdown_disp,
               (unsigned long long)st.cs_shadow_disp,
               (unsigned long long)st.cs_other_disp,
               (unsigned long long)(st.cs_other_threads>>10),
               (unsigned long long)st.cs_groups_total,
               (unsigned long long)(st.cs_threads_total>>10),
               (unsigned long long)st.cs_tg_le64,
               (unsigned long long)st.cs_tg_le256,
               (unsigned long long)st.cs_tg_le512,
               (unsigned long long)st.cs_tg_big,
               (unsigned long long)st.cs_zero_groups,
               (unsigned long long)st.cs_groups_clamped,
               (unsigned long long)st.cs_tg_shrunk,
               (unsigned long long)st.cs_hazard_barriers,
               (unsigned long long)st.cs_hazard_none,
               (unsigned long long)st.cs_uav_tex_binds,
               (unsigned long long)st.cs_uav_buf_binds,
               (unsigned long long)st.cs_srv_buf_binds,
               (unsigned long long)st.cs_lens_view_clamp,
               (unsigned long long)st.cs_bufinfo_real,
               (unsigned long long)st.cs_uav_init_counts,
               (unsigned long long)st.bc1_creates,
               (unsigned long long)st.bc2_creates,
               (unsigned long long)st.bc3_creates,
               (unsigned long long)st.bc4_creates,
               (unsigned long long)st.bc5_creates,
               (unsigned long long)st.bc6_creates,
               (unsigned long long)st.bc7_creates,
               (unsigned long long)st.bc_typeless_creates,
               (unsigned long long)st.astc_srgb_views,
               (unsigned long long)st.astc_block4_creates,
               (unsigned long long)st.astc_block6_creates,
               (unsigned long long)st.unknown_fmt_creates,
               (unsigned long long)st.genmips_calls,
               (unsigned long long)st.genmips_encoded,
               (unsigned long long)st.genmips_skip,
               (unsigned long long)st.genmips_srgb,
               (unsigned long long)st.genmips_view_subset);
        AC4Log(@"AC4CENSUS92 part=6/9 aniso%llu supp%llu minmax%llu bias%llu/%llu "
               "cube%llu 1d%llu 3d%llu misc%llu/%llu "
               "geo19=layout%llu/%llu append%llu inst%llu/%llu "
               "approx%llu unk%llu slot16%llu gt31%llu mixed%llu "
               "raster%llu/%llu/%llu/%llu/%llu blend%llu/%llu/%llu "
               "stencil%llu vp%llu/%llu/%llu sc%llu/%llu/%llu "
               "clipoff%llu ib%llu/%llu/%llu base%llu sinst%llu "
               "gs%llu/%llu/%llu adj%llu patch%llu/%llu vbmiss%llu "
               "stride%llu/%llu/%llu zero%llu "
               "def20=fin%llu/%llu imm%llu replay%llu unk%llu "
               "ondef%llu restore%llu trunc%llu maxcmd%llu "
               "statecache%llu/%llu/%llu/%llu com%llu/%llu "
               "query%llu/%llu/%llu/%llu/%llu/%llu/%llu "
               "begin%llu end%llu getdata%llu/%llu/%llu size%llu "
               "fence%llu/%llu/%llu flush%llu vblank%llu "
               "mapflag%llu/%llu/%llu defmap%llu/%llu ",
               (unsigned long long)st.sampler_aniso_true,
               (unsigned long long)st.sampler_aniso_suppressed,
               (unsigned long long)st.sampler_minmax,
               (unsigned long long)st.sampler_bias_neg,
               (unsigned long long)st.sampler_bias_pos,
               (unsigned long long)st.tex_cube_creates,
               (unsigned long long)st.tex1d_creates,
               (unsigned long long)st.tex3d_creates,
               (unsigned long long)st.tex_genmips_misc,
               (unsigned long long)st.tex_res_clamp_misc,
               (unsigned long long)st.layout_creates,
               (unsigned long long)st.layout_elems,
               (unsigned long long)st.layout_append,
               (unsigned long long)st.layout_inst_elems,
               (unsigned long long)st.layout_step_gt1,
               (unsigned long long)st.layout_approx_fmt,
               (unsigned long long)st.layout_unknown_fmt,
               (unsigned long long)st.layout_slot_ge16,
               (unsigned long long)st.layout_elem_gt31,
               (unsigned long long)st.layout_mixed_class,
               (unsigned long long)st.raster_depthclip_off,
               (unsigned long long)st.raster_wireframe,
               (unsigned long long)st.raster_cull_none,
               (unsigned long long)st.raster_scissor,
               (unsigned long long)st.raster_msaa_line,
               (unsigned long long)st.blend_a2c,
               (unsigned long long)st.blend_indep,
               (unsigned long long)st.blend_dual_src,
               (unsigned long long)st.depth_stencil_on,
               (unsigned long long)st.vp_multi,
               (unsigned long long)st.vp_neg,
               (unsigned long long)st.vp_zpartial,
               (unsigned long long)st.sc_multi,
               (unsigned long long)st.sc_partial,
               (unsigned long long)st.sc_empty_skip,
               (unsigned long long)st.depthclip_off_draws,
               (unsigned long long)st.ib16_draws,
               (unsigned long long)st.ib32_draws,
               (unsigned long long)st.ib_other_draws,
               (unsigned long long)st.base_vtx_neg,
               (unsigned long long)st.start_inst_nz,
               (unsigned long long)st.gs_point_draws,
               (unsigned long long)st.gs_line_draws,
               (unsigned long long)st.gs_tri_draws,
               (unsigned long long)st.adj_skip19,
               (unsigned long long)st.patch_skip,
               (unsigned long long)st.patch_ctrl_pts,
               (unsigned long long)st.vb_missing_bind,
               (unsigned long long)st.stride_zero,
               (unsigned long long)st.stride_big,
               (unsigned long long)st.stride_lt_need,
               (unsigned long long)st.zero_draw_skip,
               (unsigned long long)st.def_finish,
               (unsigned long long)st.def_finish_empty,
               (unsigned long long)st.def_finish_immediate,
               (unsigned long long)st.def_replay_cmds,
               (unsigned long long)st.def_execute_unknown,
               (unsigned long long)st.def_execute_on_deferred,
               (unsigned long long)st.def_restore,
               (unsigned long long)st.def_log_trunc,
               (unsigned long long)st.def_list_max_cmds,
               (unsigned long long)st.state_cache_hit,
               (unsigned long long)st.state_cache_miss,
               (unsigned long long)st.state_cache_distinct,
               (unsigned long long)st.state_cache_bypass,
               (unsigned long long)st.com_dev_addref,
               (unsigned long long)st.com_ctx_addref,
               (unsigned long long)st.q_create_event,
               (unsigned long long)st.q_create_occ,
               (unsigned long long)st.q_create_ts,
               (unsigned long long)st.q_create_disjoint,
               (unsigned long long)st.q_create_pipe,
               (unsigned long long)st.q_create_pred,
               (unsigned long long)st.q_create_other,
               (unsigned long long)st.q_begin,
               (unsigned long long)st.q_end,
               (unsigned long long)st.q_getdata,
               (unsigned long long)st.q_getdata_notready,
               (unsigned long long)st.q_getdata_noflush,
               (unsigned long long)st.q_datasize,
               (unsigned long long)st.fence_enqueue,
               (unsigned long long)st.fence_signaled,
               (unsigned long long)st.fence_invalid,
               (unsigned long long)st.flush_calls,
               (unsigned long long)st.wait_vblank,
               (unsigned long long)st.map_do_not_wait,
               (unsigned long long)st.map_invalid_type,
               (unsigned long long)st.map_unknown_flags,
               (unsigned long long)st.map_deferred,
               (unsigned long long)st.map_deferred_badtype);
        AC4Log(@"AC4CENSUS92 part=7/9 texslice%llu bufsub%llu "
               "swap21=create%llu zero%llu msaa%llu flip%llu "
               "tearflag%llu modeswitch%llu fmt%llu/%llu/%llu/%llu "
               "sync%llu/%llu/%llu/%llu pflag%llu/%llu/%llu/%llu "
               "testocc%llu wouldstill%llu tearinval%llu "
               "resize%llu/%llu/%llu/%llu/%llu target%llu "
               "fs%llu/%llu getbuf%llu/%llu framestats%llu "
               "containing%llu modes%llu/%llu closest%llu "
               "assoc%llu/%llu iscurrent%llu latency%llu/%llu/%llu "
               "offer%llu/%llu drawfmtmis%llu drawcrop%llu "
               "singleton%llu dxgiother%llu"
               " win22=peek%llu/peek_hit%llu/peek_skip%llu/dispatch%llu "
               "/dispatch_skip%llu/translate_char%llu/post%llu/post_bad%llu "
               "/queue_full%llu/class_reg%llu/class_dup%llu/win_create%llu "
               "/win_destroy%llu/defproc%llu/adjust%llu/spi%llu/metrics%llu "
               "/msgbox%llu/gdi_dc%llu/gdi_bad%llu/async_key%llu/reg_open%llu "
               "/reg_create%llu/reg_query%llu/reg_query_hit%llu/reg_set%llu "
               "/reg_close%llu/reg_bad%llu/tick%llu/qpc%llu/qpf%llu "
               "/timeconv_ok%llu/timeconv_bad%llu/va_alloc%llu "
               "/va_new_pages%llu/va_recommit_pages%llu/va_reserve%llu ",
               (unsigned long long)st.map_tex_slice,
               (unsigned long long)st.map_buf_sub,
               (unsigned long long)st.swap_create,
               (unsigned long long)st.swap_create_zero,
               (unsigned long long)st.swap_create_msaa,
               (unsigned long long)st.swap_create_flip,
               (unsigned long long)st.swap_create_tearing,
               (unsigned long long)st.swap_create_modeswitch,
               (unsigned long long)st.swap_fmt_rgba,
               (unsigned long long)st.swap_fmt_bgra,
               (unsigned long long)st.swap_fmt_srgb,
               (unsigned long long)st.swap_fmt_other,
               (unsigned long long)st.pres_sync0,
               (unsigned long long)st.pres_sync1,
               (unsigned long long)st.pres_sync_gt1,
               (unsigned long long)st.pres_sync_invalid,
               (unsigned long long)st.pres_flag_test,
               (unsigned long long)st.pres_flag_donotwait,
               (unsigned long long)st.pres_flag_tearing,
               (unsigned long long)st.pres_flag_unknown,
               (unsigned long long)st.pres_test_occluded,
               (unsigned long long)st.pres_would_still,
               (unsigned long long)st.pres_tearing_invalid,
               (unsigned long long)st.swap_resize,
               (unsigned long long)st.swap_resize_zero,
               (unsigned long long)st.swap_resize_fmt,
               (unsigned long long)st.swap_resize_bufcount,
               (unsigned long long)st.swap_resize_flags,
               (unsigned long long)st.swap_resize_target,
               (unsigned long long)st.swap_fullscreen_set,
               (unsigned long long)st.swap_fullscreen_get,
               (unsigned long long)st.swap_getbuffer,
               (unsigned long long)st.swap_getbuffer_bad,
               (unsigned long long)st.swap_framestats,
               (unsigned long long)st.swap_containing,
               (unsigned long long)st.output_mode_list,
               (unsigned long long)st.output_mode_cap,
               (unsigned long long)st.output_closest,
               (unsigned long long)st.factory_assoc_set,
               (unsigned long long)st.factory_assoc_get,
               (unsigned long long)st.factory_iscurrent,
               (unsigned long long)st.latency_set,
               (unsigned long long)st.latency_get,
               (unsigned long long)st.latency_value,
               (unsigned long long)st.offer_calls,
               (unsigned long long)st.reclaim_calls,
               (unsigned long long)st.drawable_fmt_mismatch,
               (unsigned long long)st.drawable_crop,
               (unsigned long long)st.dxgi_singleton_reuse,
               (unsigned long long)st.dxgi_other,
               (unsigned long long)w22.peek,
               (unsigned long long)w22.peek_hit,
               (unsigned long long)w22.peek_skip,
               (unsigned long long)w22.dispatch,
               (unsigned long long)w22.dispatch_skip,
               (unsigned long long)w22.translate_char,
               (unsigned long long)w22.post,
               (unsigned long long)w22.post_bad,
               (unsigned long long)w22.queue_full,
               (unsigned long long)w22.class_reg,
               (unsigned long long)w22.class_dup,
               (unsigned long long)w22.win_create,
               (unsigned long long)w22.win_destroy,
               (unsigned long long)w22.defproc,
               (unsigned long long)w22.adjust,
               (unsigned long long)w22.spi,
               (unsigned long long)w22.metrics,
               (unsigned long long)w22.msgbox,
               (unsigned long long)w22.gdi_dc,
               (unsigned long long)w22.gdi_bad,
               (unsigned long long)w22.async_key,
               (unsigned long long)w22.reg_open,
               (unsigned long long)w22.reg_create,
               (unsigned long long)w22.reg_query,
               (unsigned long long)w22.reg_query_hit,
               (unsigned long long)w22.reg_set,
               (unsigned long long)w22.reg_close,
               (unsigned long long)w22.reg_bad,
               (unsigned long long)w22.tick,
               (unsigned long long)w22.qpc,
               (unsigned long long)w22.qpf,
               (unsigned long long)w22.timeconv_ok,
               (unsigned long long)w22.timeconv_bad,
               (unsigned long long)w22.va_alloc,
               (unsigned long long)w22.va_new_pages,
               (unsigned long long)w22.va_recommit_pages,
               (unsigned long long)w22.va_reserve);
        AC4Log(@"AC4CENSUS92 part=8/9 /va_fail%llu/va_bad%llu/va_free%llu/decommit_pages%llu "
               "/vprotect%llu/vquery_commit%llu/vquery_reserve%llu "
               "/vquery_free%llu/memstatus%llu/path_ci%llu/path_ambig%llu "
               "/path_basename%llu/path_trunc%llu/path_device%llu/attrs%llu "
               "/attrs_pathnf%llu/find_dos%llu/trunc_nowrite%llu/copy_move%llu "
               "/copy_exists%llu/filetime_fill%llu/locale_info%llu "
               "/locale_bad_lcid%llu/locale_unknown%llu/cp_conv%llu "
               "/cp_invalid%llu/lcmap_compare%llu"
               " crt23=f80ld%llu/sub%llu/unnorm%llu/nan%llu/inf%llu"
               "/ovf%llu/udf%llu/f80st%llu/stnan%llu/cvtindef%llu"
               "/fistindef%llu/f32rc%llu/movs%llu/stos%llu/scan%llu"
               "/strbytes%llu/overlap%llu/df%llu/mxcsr%llu/mxrc%llu"
               "/mxftz%llu/seh%llu/handler%llu/cont_exec%llu/cont_search%llu"
               "/unhandled%llu/nested%llu/noncont%llu/unwind%llu"
               "/unwind_frames%llu/synthrec%llu/tls_alloc%llu/tls_free%llu"
               "/tls_get%llu/tls_set%llu/tls_bad%llu/tls_clear%llu"
               "/tls_tmpl_blocked%llu"
               " net24=ws_startup%llu/ws_cleanup%llu/ws_notinit%llu/ws_socket_fail%llu/ws_close_bad%llu"
               "/ws_select%llu/ws_select_timeout%llu/ws_event%llu/ws_event_bad%llu/ws_overlapped%llu"
               "/ws_addr_ok%llu/ws_addr_bad%llu/ws_host_local%llu/ws_host_remote%llu/ws_gai_local%llu"
               "/ws_gai_remote%llu/ws_gni%llu/ws_iphlp%llu/ws_cookie%llu/steam_init%llu/steam_shutdown%llu",
               (unsigned long long)w22.va_fail,
               (unsigned long long)w22.va_bad,
               (unsigned long long)w22.va_free,
               (unsigned long long)w22.decommit_pages,
               (unsigned long long)w22.vprotect,
               (unsigned long long)w22.vquery_commit,
               (unsigned long long)w22.vquery_reserve,
               (unsigned long long)w22.vquery_free,
               (unsigned long long)w22.memstatus,
               (unsigned long long)w22.path_ci,
               (unsigned long long)w22.path_ambig,
               (unsigned long long)w22.path_basename,
               (unsigned long long)w22.path_trunc,
               (unsigned long long)w22.path_device,
               (unsigned long long)w22.attrs,
               (unsigned long long)w22.attrs_pathnf,
               (unsigned long long)w22.find_dos,
               (unsigned long long)w22.trunc_nowrite,
               (unsigned long long)w22.copy_move,
               (unsigned long long)w22.copy_exists,
               (unsigned long long)w22.filetime_fill,
               (unsigned long long)w22.locale_info,
               (unsigned long long)w22.locale_bad_lcid,
               (unsigned long long)w22.locale_unknown,
               (unsigned long long)w22.cp_conv,
               (unsigned long long)w22.cp_invalid,
               (unsigned long long)w22.lcmap_compare,
               (unsigned long long)c23.f80_load,
               (unsigned long long)c23.f80_subnorm,
               (unsigned long long)c23.f80_unnorm,
               (unsigned long long)c23.f80_nan,
               (unsigned long long)c23.f80_inf,
               (unsigned long long)c23.f80_overflow,
               (unsigned long long)c23.f80_underflow,
               (unsigned long long)c23.f80_store,
               (unsigned long long)c23.f80_store_nan,
               (unsigned long long)c23.cvt_indef,
               (unsigned long long)c23.fist_indef,
               (unsigned long long)c23.f32_rc_round,
               (unsigned long long)c23.str_movs,
               (unsigned long long)c23.str_stos,
               (unsigned long long)c23.str_scas_cmps,
               (unsigned long long)c23.str_bytes,
               (unsigned long long)c23.str_overlap,
               (unsigned long long)c23.str_df,
               (unsigned long long)c23.mxcsr_load,
               (unsigned long long)c23.mxcsr_rc_nondefault,
               (unsigned long long)c23.mxcsr_ftz_daz,
               (unsigned long long)c23.seh_raise,
               (unsigned long long)c23.seh_handler,
               (unsigned long long)c23.seh_continue_exec,
               (unsigned long long)c23.seh_continue_search,
               (unsigned long long)c23.seh_unhandled,
               (unsigned long long)c23.seh_nested_collided,
               (unsigned long long)c23.seh_noncontinuable,
               (unsigned long long)c23.rtl_unwind,
               (unsigned long long)c23.rtl_unwind_frames,
               (unsigned long long)c23.rtl_unwind_synth_rec,
               (unsigned long long)c23.tls_alloc,
               (unsigned long long)c23.tls_free,
               (unsigned long long)c23.tls_get,
               (unsigned long long)c23.tls_set,
               (unsigned long long)c23.tls_bad,
               (unsigned long long)c23.tls_clear_threads,
               (unsigned long long)c23.tls_free_template_blocked,
               (unsigned long long)n24.ws_startup,
               (unsigned long long)n24.ws_cleanup,
               (unsigned long long)n24.ws_notinit,
               (unsigned long long)n24.ws_socket_fail,
               (unsigned long long)n24.ws_close_bad,
               (unsigned long long)n24.ws_select,
               (unsigned long long)n24.ws_select_timeout,
               (unsigned long long)n24.ws_event,
               (unsigned long long)n24.ws_event_bad,
               (unsigned long long)n24.ws_overlapped,
               (unsigned long long)n24.ws_addr_ok,
               (unsigned long long)n24.ws_addr_bad,
               (unsigned long long)n24.ws_host_local,
               (unsigned long long)n24.ws_host_remote,
               (unsigned long long)n24.ws_gai_local,
               (unsigned long long)n24.ws_gai_remote,
               (unsigned long long)n24.ws_gni,
               (unsigned long long)n24.ws_iphlp,
               (unsigned long long)n24.ws_cookie,
               (unsigned long long)n24.steam_init,
               (unsigned long long)n24.steam_shutdown);
        AC4Log(@"AC4CENSUS92 part=9/9 /steam_iface%llu/steam_method%llu/steam_cb_reg%llu/steam_cb_unreg%llu/steam_restart%llu"
               "/uplay_startup24%llu/uplay_quit%llu/uplay_update%llu/uplay_event%llu/uplay_singleton%llu"
               "/uplay_bad_out%llu/gfsdk_ssao%llu/gfsdk_shadow%llu/gfsdk_godrays%llu/gfsdk_gsa%llu"
               "/gfsdk_out_write%llu/gfsdk_unsupported%llu/load_physx%llu/load_apex%llu/load_cuda%llu"
               "/load_other_fail%llu/proc_ok%llu/proc_miss%llu/proc_wrong_module%llu/di_create%llu"
               "/di_device%llu/di_device_unknown%llu/di_caps%llu/di_prop%llu/di_acquire%llu/di_state%llu"
               "/di_state_unacquired%llu/di_enum%llu/di_ref%llu/xi_state%llu/xi_caps%llu/xi_rumble%llu"
               "/xi_bad_user%llu/xi_bad_arg%llu/xi_notconn%llu/bink_open24%llu/bink_open_bad%llu"
               "/bink_close_bad%llu/bink_loop%llu/bink_goto_clamp%llu/bink_pause%llu/bink_bad_handle%llu"
               "/bink_no_planes%llu/bink_bad_pitch%llu"
               " io28=resolve_exact%llu/resolve_scan%llu/resolve_miss%llu"
               "/ov_read%llu/ov_write%llu/ov_partial_eof%llu/ov_eof%llu"
               "/ov_bad%llu/ov_pos_restored%llu/ov_no_ov%llu"
               "/read_denied%llu/write_denied%llu/append_write%llu"
               "/trunc_denied%llu/dir_handle%llu/delete_on_close%llu"
               "/write_through%llu/share_would_block%llu/lock_ok%llu"
               "/lock_conflict%llu/unlock_ok%llu/unlock_bad%llu"
               "/cancel_ok%llu/cancel_bad%llu/getov_ok%llu/getov_eof%llu"
               "/getov_incomplete%llu/getov_bad%llu/copy_atomic%llu"
               "/copy_direct%llu/copy_same%llu/copy_fail%llu"
               "/save_rotate%llu/find_hash_dedup%llu/neg_seek%llu",
               (unsigned long long)n24.steam_iface,
               (unsigned long long)n24.steam_method,
               (unsigned long long)n24.steam_cb_reg,
               (unsigned long long)n24.steam_cb_unreg,
               (unsigned long long)n24.steam_restart,
               (unsigned long long)n24.uplay_startup24,
               (unsigned long long)n24.uplay_quit,
               (unsigned long long)n24.uplay_update,
               (unsigned long long)n24.uplay_event,
               (unsigned long long)n24.uplay_singleton,
               (unsigned long long)n24.uplay_bad_out,
               (unsigned long long)n24.gfsdk_ssao,
               (unsigned long long)n24.gfsdk_shadow,
               (unsigned long long)n24.gfsdk_godrays,
               (unsigned long long)n24.gfsdk_gsa,
               (unsigned long long)n24.gfsdk_out_write,
               (unsigned long long)n24.gfsdk_unsupported,
               (unsigned long long)n24.load_physx,
               (unsigned long long)n24.load_apex,
               (unsigned long long)n24.load_cuda,
               (unsigned long long)n24.load_other_fail,
               (unsigned long long)n24.proc_ok,
               (unsigned long long)n24.proc_miss,
               (unsigned long long)n24.proc_wrong_module,
               (unsigned long long)n24.di_create,
               (unsigned long long)n24.di_device,
               (unsigned long long)n24.di_device_unknown,
               (unsigned long long)n24.di_caps,
               (unsigned long long)n24.di_prop,
               (unsigned long long)n24.di_acquire,
               (unsigned long long)n24.di_state,
               (unsigned long long)n24.di_state_unacquired,
               (unsigned long long)n24.di_enum,
               (unsigned long long)n24.di_ref,
               (unsigned long long)n24.xi_state,
               (unsigned long long)n24.xi_caps,
               (unsigned long long)n24.xi_rumble,
               (unsigned long long)n24.xi_bad_user,
               (unsigned long long)n24.xi_bad_arg,
               (unsigned long long)n24.xi_notconn,
               (unsigned long long)n24.bink_open24,
               (unsigned long long)n24.bink_open_bad,
               (unsigned long long)n24.bink_close_bad,
               (unsigned long long)n24.bink_loop,
               (unsigned long long)n24.bink_goto_clamp,
               (unsigned long long)n24.bink_pause,
               (unsigned long long)n24.bink_bad_handle,
               (unsigned long long)n24.bink_no_planes,
               (unsigned long long)n24.bink_bad_pitch,
               (unsigned long long)i28.resolve_exact,
               (unsigned long long)i28.resolve_scan,
               (unsigned long long)i28.resolve_miss,
               (unsigned long long)i28.ov_read,
               (unsigned long long)i28.ov_write,
               (unsigned long long)i28.ov_partial_eof,
               (unsigned long long)i28.ov_eof,
               (unsigned long long)i28.ov_bad,
               (unsigned long long)i28.ov_pos_restored,
               (unsigned long long)i28.ov_no_ov_on_ov_handle,
               (unsigned long long)i28.read_denied,
               (unsigned long long)i28.write_denied,
               (unsigned long long)i28.append_write,
               (unsigned long long)i28.trunc_denied,
               (unsigned long long)i28.dir_handle,
               (unsigned long long)i28.delete_on_close,
               (unsigned long long)i28.write_through,
               (unsigned long long)i28.share_would_block,
               (unsigned long long)i28.lock_ok,
               (unsigned long long)i28.lock_conflict,
               (unsigned long long)i28.unlock_ok,
               (unsigned long long)i28.unlock_bad,
               (unsigned long long)i28.cancel_ok,
               (unsigned long long)i28.cancel_bad,
               (unsigned long long)i28.getov_ok,
               (unsigned long long)i28.getov_eof,
               (unsigned long long)i28.getov_incomplete,
               (unsigned long long)i28.getov_bad,
               (unsigned long long)i28.copy_atomic,
               (unsigned long long)i28.copy_direct,
               (unsigned long long)i28.copy_same,
               (unsigned long long)i28.copy_fail,
               (unsigned long long)i28.save_rotate,
               (unsigned long long)i28.find_hash_dedup,
               (unsigned long long)i28.neg_seek);

        /* phase113 AC4LOG113: one interval line naming every
         * subsystem (Hamza 100000% log, one run tells all).
         * Deltas per present; counters only, ~10s cadence. */
        { uint64_t dp = st.presents>_v113.presents ? st.presents-_v113.presents : 1;
          /* phase114: 1.12 sync_new underflowed to 2^64-960
           * when a counter reset between intervals. Clamp. */
          #define D113(f) ((unsigned long long)((st.f>_v113.f?st.f-_v113.f:0)/dp))
          #define N113(f) ((unsigned long long)(st.f>_v113.f?st.f-_v113.f:0))
          AC4Log(@"AC4LOG113 ver=%@ fps=%.1f frame=p50_%llums/p95_%llums/max_%llums/n%llu "
                 "cpu=encode_us_pf%llu/encode_calls_pf%llu/commit_wait_ms%llu/lock_wait_ms%llu "
                 "gpu=avg%llums/max%llums/frame_last%llums/cb_done%llu/inflight%llu "
                 "worst=seq%llu/pres%llu/gpu%llums/passes%llu/draws%llu/attach%llumb/binds%llu "
                 "pf=passes%llu/draws%llu/indexed%llu/dispatch%llu/indices%llu/binds%llu/maps%llu/attachmb%llu/copymb%llu "
                 "bad=err_new%llu/disc_new%llu/tout_new%llu/skipfr_new%llu/hold_new%llu/rel_new%llu/tornskip%llu/stale_age%llu "
                 "first_err=pres%llu/code%llu/topkey%016llx fault=dist%llu/top%llu/%016llx/qkeys%llu/qskip%llu/perr%llu "
                 "pipe=hits_new%llu/sync_new%llu/fail%llu/fail_vs%08x/fail_ps%08x/evict%llu/live%u "
                 "mem=ram%.0fmb/avail%.0fmb/cap%umb/tex%llumb/rt%llumb/samp%llumb/buf%llumb/gpu%llumb/budget_down%llu/pressure%llu "
                 "ring=full%llu/ovf%llu/back%llu ib=hit%llu/miss%llu/saved%llu/unscan%llu oob=vb%llu/excess%llu/inst%llu "
                 "shader=built%llu/cs%llu/skip_pipe%llu census_swap=%llux%llu "
                 "sound=%s/underrun_new%llu/drift_ms%lld control=%s thermal=%ld lowpower=%d "
                 "present=blits_new%llu/retry%llu/drawable_skip%llu/committed%llu/discarded%llu "
                 /* phase231: traffic split pf + worst-CB full
                  * composition; deltas vs _v113 like pf=. */
                 "v231=passpix_kpf%llu/empty_pf%llu/msaa_pf%llu/atlas_pf%llu/rt1024_pf%llu/rt2048_pf%llu/rtgt_pf%llu "
                 "brk=rt%llu/copy%llu/disp%llu bind=buf%llu/tex%llu/samp%llu/bpskip%llu/bpmiss%llu "
                 "mapkb=ren%llu/back%llu ringkb_pf%llu attachld_mbpf%llu/attachst_mbpf%llu "
                 "worst231=idx%llu/disp%llu/copy%llumb/passpix_k%llu/maps%llu/ringkb%llu/top%016llx/topdraws%llu/topidx%llu",
                 AC4BuildVer(),_fps,
                 (unsigned long long)st.frame_p50_ms,(unsigned long long)st.frame_p95_ms,
                 (unsigned long long)st.frame_max_ms,(unsigned long long)st.frame_samples,
                 D113(log113_encode_us),D113(log113_encode_calls),
                 (unsigned long long)((st.commit_wait_us>_v113.commit_wait_us?st.commit_wait_us-_v113.commit_wait_us:0)/1000),
                 (unsigned long long)((st.lock_wait_us>_v113.lock_wait_us?st.lock_wait_us-_v113.lock_wait_us:0)/1000),
                 (unsigned long long)(st.gpu_cb_n?(st.gpu_ms_sum>_v113.gpu_ms_sum?st.gpu_ms_sum-_v113.gpu_ms_sum:0)/((st.gpu_cb_n-_v113.gpu_cb_n)?(st.gpu_cb_n-_v113.gpu_cb_n):1):0),
                 (unsigned long long)st.gpu_ms_max,(unsigned long long)st.frame_gpu_ms_last,
                 N113(cb_completed),(unsigned long long)st.cb_inflight,
                 (unsigned long long)st.log113_worst_seq,(unsigned long long)st.log113_worst_present,
                 (unsigned long long)st.log113_worst_gpu_ms,(unsigned long long)st.log113_worst_passes,
                 (unsigned long long)st.log113_worst_draws,(unsigned long long)st.log113_worst_attach_mb,
                 (unsigned long long)st.log113_worst_binds,
                 D113(render_passes),D113(draws),D113(draw_indexed),D113(dispatches),
                 D113(indices_total),D113(bind_api_calls),D113(maps),
                 (unsigned long long)(((st.attach_bytes>_v113.attach_bytes?st.attach_bytes-_v113.attach_bytes:0)>>20)/dp),
                 (unsigned long long)(((st.copy_bytes>_v113.copy_bytes?st.copy_bytes-_v113.copy_bytes:0)>>20)/dp),
                 N113(cb_errors),N113(discarded_frames),N113(cb_timeouts),
                 N113(skip_frames),N113(skip_hold_frames),N113(skip_hold_release),
                 N113(log113_torn_blit_skipped),
                 (unsigned long long)(st.presents>st.log113_last_blit_present?st.presents-st.log113_last_blit_present:0),
                 (unsigned long long)st.log113_first_err_present,
                 (unsigned long long)st.log113_first_err_code,
                 (unsigned long long)st.log113_first_err_topkey,
                 (unsigned long long)st.fault_distinct,(unsigned long long)st.fault_top_repeat,
                 (unsigned long long)st.fault_top_key,(unsigned long long)st.quarantine_keys,
                 (unsigned long long)st.quarantine_skips,(unsigned long long)st.present_cb_errors,
                 N113(pipe_cache_hits),N113(sync_pipe_compiles),
                 (unsigned long long)st.pipe_failures,st.last_pipe_fail_vs,st.last_pipe_fail_ps,
                 (unsigned long long)ac4_metal_pipeline_evictions(),ac4_metal_live_pipelines(),
                 ramMB,self.availableBytes/1048576.0,capMB,
                 (unsigned long long)st.tex_resident_mb,(unsigned long long)st.tex_rt_mb,
                 (unsigned long long)st.tex_sampled_mb,(unsigned long long)st.buf_resident_mb,
                 (unsigned long long)st.gpu_alloc_mb,
                 (unsigned long long)st.tex_budget_downgrades,(unsigned long long)st.pressure_events,
                 (unsigned long long)st.ring_full_maps,(unsigned long long)st.ring_overflow_maps,
                 (unsigned long long)st.ring_backing_maps,
                 (unsigned long long)st.ib_span_hit,(unsigned long long)st.ib_span_miss,
                 (unsigned long long)st.ib_span_saved,(unsigned long long)st.ib_unscanned,
                 (unsigned long long)st.vb_oob_skip,(unsigned long long)st.vb_oob_excess,
                 (unsigned long long)st.inst_oob_skip,
                 (unsigned long long)st.shaders_built,(unsigned long long)st.cs_pipelines_built,
                 (unsigned long long)st.skipped_no_pipeline,
                 (unsigned long long)st.swap_w,(unsigned long long)st.swap_h,
                 sound,(unsigned long long)(au.underrun_frames>_v113Underrun?au.underrun_frames-_v113Underrun:0),au_queue_ms,
                 control,(long)NSProcessInfo.processInfo.thermalState,
                 (int)NSProcessInfo.processInfo.lowPowerModeEnabled,
                 N113(present_blits),(unsigned long long)st.present_blit_retries,
                 (unsigned long long)st.drawable_skips,
                 N113(log113_frame_committed),N113(log113_frame_discarded),
                 D113(pass_pixels)>>10,D113(pass_empty),D113(pass_msaa),
                 D113(ds_only_atlas),D113(rt_le1024),D113(rt_le2048),
                 D113(rt_gt2048),
                 D113(pass_break_rt),D113(pass_break_copy),
                 D113(pass_break_dispatch),
                 D113(bind_buf_calls),D113(bind_tex_calls),
                 D113(bind_samp_calls),D113(bind_plan_skip),
                 D113(bind_plan_miss),
                 D113(map_rename_bytes)>>10,D113(map_backing_bytes)>>10,
                 D113(ring_alloc_bytes)>>10,
                 (unsigned long long)(((st.attach_load_bytes>_v113.attach_load_bytes?st.attach_load_bytes-_v113.attach_load_bytes:0)>>20)/dp),
                 (unsigned long long)(((st.attach_store_bytes>_v113.attach_store_bytes?st.attach_store_bytes-_v113.attach_store_bytes:0)>>20)/dp),
                 (unsigned long long)st.log231_worst_indices,
                 (unsigned long long)st.log231_worst_dispatch,
                 (unsigned long long)st.log231_worst_copy_mb,
                 (unsigned long long)st.log231_worst_passpix_k,
                 (unsigned long long)st.log231_worst_maps,
                 (unsigned long long)st.log231_worst_ring_kb,
                 (unsigned long long)st.log231_worst_topkey,
                 (unsigned long long)st.log231_worst_top_draws,
                 (unsigned long long)st.log231_worst_top_indices);
          #undef D113
          #undef N113
          _v113 = st; _v113Underrun = au.underrun_frames; }
        /* Phase88 verdict persistence: one compact fsynced
         * session line per verdict (ac4-session.log + ac4.log),
         * maxima included, so an early grab still judges play. */
        { NSString *sess=[NSString stringWithFormat:
              @"AC4SESSION ver=%@ presents=%llu max_presents=%llu "
               "fps=%.1f fps_max=%.1f ram=%.0fMB ram_max=%.0fMB "
               "watch=%s blocks=%s fpsv=%s ramv=%s sound=%s "
               "control=%s dispatch=%llu err=%llu disc=%llu "
               "sync_pipe=%llu skip_pipe=%llu recipes=%llu/%llu "
               "recipes_seed=%llu/%llu swap=%llux%llu "
               "frame_p95=%llums gpu_ms_max=%llu "
               "v101=ringbind%llu/segnew%llu/noovren%llu/noovback%llu "
               "v102=vboob%llu/excess%llu/ibscan%llu/ibunscan%llu/instoob%llu "
               "v104=ibhit%llu/ibmiss%llu/ibsaved%llu/skiptrig%llu/skipmap%llu/skipfr%llu "
               "v105=qtop%llu/qadd%llu/opwrap%llu v107=padbuf%llu/padsavedkb%llu v108=hold%llu/rel%llu v110=holdin%llu/framegpu%llu/tinycb%llu v111=clearpend%llu/skipcb%llu/reentry%llu/holdmax%llu v113=worstgpu%llu/worstpres%llu/firsterr%llu/tornskip%llu/encodeus%llu/stale%llu v114=hazard_untracked_ring1/enc_sample32/built%llu/firsterr_topkey%016llx v116=wgcache%llu/wgmb%llu/wgadopt%llu/wgevict%llu "
               "v118save=open%llu/close%llu/read%llu/write%llu/setname%llu/remove%llu/getsg%llu lastgetsg%llu lastopen%llu/%llu/%llu lastread%llu/%llu/%llu "
               "v118wg=missmips%llu/missfmt%llu/missdims%llu/missnoentry%llu/adoptmb%llu/reloaded%llu/pressevict%llu "
               "v118traffic=bp_skip%llu/bp_miss%llu/bp_cbbinds%llu/mapcoal_opp%llu/mapcoal_kb%llu",
              AC4BuildVer(),(unsigned long long)st.presents,
              (unsigned long long)_maxPresents,_fps,_maxFps,
              ramMB,_maxRamMB,watch,blocks,fpsv,ramv,sound,
              control,(unsigned long long)st.dispatches,
              (unsigned long long)st.cb_errors,
              (unsigned long long)st.discarded_frames,
              (unsigned long long)st.sync_pipe_compiles,
              (unsigned long long)st.skipped_no_pipeline,
              (unsigned long long)st.recipes_prebuilt,
              (unsigned long long)st.recipes_recorded,
              (unsigned long long)st.recipes_seeded,
              (unsigned long long)st.recipes_seed_total,
              (unsigned long long)st.swap_w,
              (unsigned long long)st.swap_h,
              (unsigned long long)st.frame_p95_ms,
              (unsigned long long)st.gpu_ms_max,
              (unsigned long long)st.ring_bind_touches,
              (unsigned long long)st.ring_bind_seg_new,
              (unsigned long long)st.noov_rename_lag,
              (unsigned long long)st.noov_backing_lag,
              (unsigned long long)st.vb_oob_skip,
              (unsigned long long)st.vb_oob_excess,
              (unsigned long long)st.ib_scan_indices,
              (unsigned long long)st.ib_unscanned,
              (unsigned long long)st.inst_oob_skip,
              (unsigned long long)st.ib_span_hit,
              (unsigned long long)st.ib_span_miss,
              (unsigned long long)st.ib_span_saved,
              (unsigned long long)st.skip_trig_disc,
              (unsigned long long)st.skip_map_bypass,
              (unsigned long long)st.skip_frames,
              (unsigned long long)st.qtop_hits,
              (unsigned long long)st.qtop_added,
              (unsigned long long)st.op_ring_wraps,
              (unsigned long long)st.pad_trim_buffers,
              (unsigned long long)st.pad_trim_saved_kb,
              (unsigned long long)st.skip_hold_frames,
              (unsigned long long)st.skip_hold_release,
              (unsigned long long)st.skip_hold_entries,
              (unsigned long long)st.frame_gpu_ms_last,
              (unsigned long long)st.tiny_cb_completions,
              (unsigned long long)st.skip_clear_pended,
              (unsigned long long)st.skip_cb_dropped,
              (unsigned long long)st.skip_hold_reentry,
              (unsigned long long)st.skip_hold_max,
              (unsigned long long)st.log113_worst_gpu_ms,
              (unsigned long long)st.log113_worst_present,
              (unsigned long long)st.log113_first_err_present,
              (unsigned long long)st.log113_torn_blit_skipped,
              (unsigned long long)st.log113_encode_us,
              (unsigned long long)(st.presents>st.log113_last_blit_present?st.presents-st.log113_last_blit_present:0),
              (unsigned long long)st.shaders_built,
              (unsigned long long)st.log113_first_err_topkey,
              (unsigned long long)st.wg_cache_count,
              (unsigned long long)st.wg_cache_mb,
              (unsigned long long)st.wg_adopted,
              (unsigned long long)st.wg_evicted,
              (unsigned long long)bk.uplay_save_open,
              (unsigned long long)bk.uplay_save_close,
              (unsigned long long)bk.uplay_save_reads,
              (unsigned long long)bk.uplay_save_writes,
              (unsigned long long)bk.uplay_save_setname,
              (unsigned long long)bk.uplay_save_remove,
              (unsigned long long)bk.uplay_save_getsavegames,
              (unsigned long long)bk.save_last_getsavegames_count,
              (unsigned long long)bk.save_last_open_slot,
              (unsigned long long)bk.save_last_open_mode,
              (unsigned long long)bk.save_last_open_ok,
              (unsigned long long)bk.save_last_read_want,
              (unsigned long long)bk.save_last_read_off,
              (unsigned long long)bk.save_last_read_got,
              (unsigned long long)st.wg_miss_mips,
              (unsigned long long)st.wg_miss_fmt,
              (unsigned long long)st.wg_miss_dims,
              (unsigned long long)st.wg_miss_noentry,
              (unsigned long long)(st.wg_adopt_bytes>>20),
              (unsigned long long)st.wg_resident_reloaded,
              (unsigned long long)st.wg_pressure_evicted,
              (unsigned long long)st.bind_plan_skip,
              (unsigned long long)st.bind_plan_miss,
              (unsigned long long)st.bind_plan_cb_binds,
              (unsigned long long)st.map_coalesce_opp,
              (unsigned long long)(st.map_coalesce_bytes>>10)];
          AC4SessionAppend(sess); AC4Log(@"%@",sess); }
        _vErr = st.cb_errors; _vDisc = st.discarded_frames;
        _vGpuSum = st.gpu_ms_sum; _vGpuN = st.gpu_cb_n;
        _vBinds = st.bind_api_calls; _vPresents = st.presents;
        _vSkipPipe = st.skipped_no_pipeline;
        _vBlits = st.present_blits;
        _vPasses = st.render_passes; _vAttach = st.attach_bytes;
        _vCopy = st.copy_bytes; _vMaps = st.maps; /* phase93 */
        _vAttachLd = st.attach_load_bytes;
        _vAttachSt = st.attach_store_bytes; /* round4 */
        _vIo = io; _vSyncPipeUs = st.sync_pipe_us; /* round6 */
        _vTexUpUs = st.tex_upload_us;
        _vCommitWaitUs = st.commit_wait_us;
        _vLockWaitUs = st.lock_wait_us;
        _vUnderrun = au.underrun_frames;
    }
    if(_log){@try{[_log writeData:[l dataUsingEncoding:NSUTF8StringEncoding]];
        [_log synchronizeFile]; /* phase88 flush periodic */ }
        @catch(NSException*e){_log=nil;}}}
- (void)startWithLogPath:(NSString *)path interval:(NSTimeInterval)sec{
    [NSFileManager.defaultManager createFileAtPath:path contents:nil attributes:nil];
    _log=[NSFileHandle fileHandleForWritingAtPath:path];
    _timer=[NSTimer scheduledTimerWithTimeInterval:sec target:self
        selector:@selector(tick) userInfo:nil repeats:YES];
    [self tick]; /* first periodic line now, not one interval late */}
- (void)stop{[_timer invalidate];_timer=nil;[_log closeFile];_log=nil;}
@end
