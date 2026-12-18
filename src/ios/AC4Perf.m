#import "AC4Perf.h"
#import "AC4Settings.h"
#import "AC4Log.h"
#include <mach/mach.h>
#include "../metal/metal_backend.h"
@implementation AC4Perf{ NSTimer*_timer; NSFileHandle*_log;
    uint64_t _lastPresents; NSDate*_lastTime; double _fps; }
+ (instancetype)shared{static AC4Perf*s;static dispatch_once_t o;
    dispatch_once(&o,^{s=[AC4Perf new];});return s;}
+ (uint64_t)physFootprintBytes{
    task_vm_info_data_t info;mach_msg_type_number_t n=TASK_VM_INFO_COUNT;
    if(task_info(mach_task_self(),TASK_VM_INFO,(task_info_t)&info,&n)!=KERN_SUCCESS)
        return 0;return info.phys_footprint;}
- (double)fps{return _fps;}
- (uint64_t)footprintBytes{return AC4Perf.physFootprintBytes;}
- (NSString *)line{Ac4MetalStats st;ac4_metal_stats(&st);
    uint64_t fp=self.footprintBytes;uint32_t cap=AC4Settings.shared.appBudgetMB;
    return [NSString stringWithFormat:
      @"AC4PERF ram=%.0fMB cap=%uMB fps=%.1f presents=%llu draws=%llu "
       "indexed=%llu dispatch=%llu pipelines=%u evictions=%u astc_ph=%llu",
      fp/1048576.0,cap,_fps,(unsigned long long)st.presents,
      (unsigned long long)st.draws,(unsigned long long)st.draw_indexed,
      (unsigned long long)st.dispatches,ac4_metal_live_pipelines(),
      ac4_metal_pipeline_evictions(),(unsigned long long)st.astc_placeholders];}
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
        selector:@selector(tick) userInfo:nil repeats:YES];}
- (void)stop{[_timer invalidate];_timer=nil;[_log closeFile];_log=nil;}
@end
