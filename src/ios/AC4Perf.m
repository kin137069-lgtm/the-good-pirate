#import "AC4Perf.h"
#import "AC4Settings.h"
#import "AC4Log.h"
#include <mach/mach.h>
#include <dlfcn.h> /* runtime lookup only, see availableMemoryBytes */
#include "../metal/metal_backend.h"
@implementation AC4Perf{ NSTimer*_timer; NSFileHandle*_log;
    uint64_t _lastPresents; NSDate*_lastTime; double _fps; }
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
    NSString*l=[self.line stringByAppendingString:@"\n"];
    AC4Log(@"%@",self.line); /* NSLog + Documents/ac4.log */
    if(_log){@try{[_log writeData:[l dataUsingEncoding:NSUTF8StringEncoding]];}
        @catch(NSException*e){_log=nil;}}}
- (void)startWithLogPath:(NSString *)path interval:(NSTimeInterval)sec{
    [NSFileManager.defaultManager createFileAtPath:path contents:nil attributes:nil];
    _log=[NSFileHandle fileHandleForWritingAtPath:path];
    _timer=[NSTimer scheduledTimerWithTimeInterval:sec target:self
        selector:@selector(tick) userInfo:nil repeats:YES];
    [self tick]; /* first periodic line now, not one interval late */}
- (void)stop{[_timer invalidate];_timer=nil;[_log closeFile];_log=nil;}
@end
