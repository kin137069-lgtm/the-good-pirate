#import "AC4Game.h"
#import "AC4Settings.h"
#import "AC4Perf.h"
#include <string.h>
#include <stdlib.h>
extern "C" {
#include "../runtime/cpu.h"
#include "../runtime/runtime.h"
#include "../runtime/kernel32.h"
#include "../runtime/loader.h"
#include "../runtime/threads.h"
#include "../metal/metal_backend.h"
extern const Ac4FnEntry ac4_boot_fns[];
extern const int ac4_boot_fns_count;
}
static Cpu g_cpu;
static void bake_cb(float f, void *ctx){
    AC4Game *g=(__bridge AC4Game *)ctx;
    if(g.bakeProgress) g.bakeProgress(f, @"Baking Metal pipelines");}
@implementation AC4Game{ BOOL _running; }
+ (instancetype)shared{static AC4Game*s;static dispatch_once_t o;
    dispatch_once(&o,^{s=[AC4Game new];});return s;}
- (BOOL)running{return _running;}
- (NSString *)documentsRoot{
    return NSSearchPathForDirectoriesInDomains(NSDocumentDirectory,
        NSUserDomainMask,YES).firstObject;}
/* Bundle game/ wins; Documents/game (copied via Files/Finder file
   sharing) is the fast device-proof path that keeps the IPA ~300 MB
   instead of bundling ~21 GB of data. Same fallback for msl/sidecar. */
- (NSString *)gameRoot{
    NSString *r=[NSBundle.mainBundle pathForResource:@"game" ofType:nil];
    NSFileManager *fm=NSFileManager.defaultManager;
    if(r&&[fm fileExistsAtPath:[r stringByAppendingPathComponent:@"AC4BFSP.exe"]])
        return r;
    NSString *docs=[self.documentsRoot stringByAppendingPathComponent:@"game"];
    if([fm fileExistsAtPath:[docs stringByAppendingPathComponent:@"AC4BFSP.exe"]])
        return docs;
    return r?:[NSBundle.mainBundle.bundlePath stringByAppendingPathComponent:@"game"];}
- (NSString *)resourceOrDocuments:(NSString *)name{
    NSString *r=[NSBundle.mainBundle pathForResource:name ofType:nil];
    if(r) return r;
    NSString *docs=[self.documentsRoot stringByAppendingPathComponent:name];
    return [NSFileManager.defaultManager fileExistsAtPath:docs]?docs:nil;}
- (NSString *)saveRoot{
    NSString *docs=NSSearchPathForDirectoriesInDomains(NSDocumentDirectory,
        NSUserDomainMask,YES).firstObject;
    return [docs stringByAppendingPathComponent:@"save"];}
- (NSString *)supportRoot{
    NSString *s=NSSearchPathForDirectoriesInDomains(NSApplicationSupportDirectory,
        NSUserDomainMask,YES).firstObject;
    return [s stringByAppendingPathComponent:@"AC4"];}
- (BOOL)start{
    if(_running) return YES;
    NSFileManager *fm=NSFileManager.defaultManager;
    for(NSString *d in @[self.saveRoot,self.supportRoot])
        [fm createDirectoryAtPath:d withIntermediateDirectories:YES
                       attributes:nil error:nil];
    NSString *exe=[self.gameRoot stringByAppendingPathComponent:@"AC4BFSP.exe"];
    if(![fm fileExistsAtPath:exe]){
        NSLog(@"AC4 shell: game data missing at %@ (shell-only build)",exe);
        if(self.bakeProgress)self.bakeProgress(1.0,@"Game data not bundled");
        return NO;}
    _running=YES;
    [AC4Settings.shared exportEnvironment];
    NSLog(@"AC4 settings: %@",AC4Settings.shared.summary);
    [AC4Perf.shared startWithLogPath:
        [self.supportRoot stringByAppendingPathComponent:@"ac4-perf.log"] interval:2.0];
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
        AC4Settings *set=AC4Settings.shared;
        NSString *archive=[self.supportRoot
            stringByAppendingPathComponent:@"ac4-pipelines.mtlarchive"];
        NSString *msl=[self resourceOrDocuments:@"msl"]
            ?: [NSBundle.mainBundle.bundlePath stringByAppendingPathComponent:@"msl"];
        /* ASTC sidecar is env-gated in src/metal/astc_sidecar.c and
           nothing on iOS set it; wire it when the payload is present
           (bundle or Documents). Absent = exact prior placeholder path. */
        NSString *sidecar=[self resourceOrDocuments:@"astc_phase38_sidecar.bin"];
        if(sidecar){
            setenv("AC4_ASTC_SIDECAR",sidecar.UTF8String,1);
            setenv("AC4_ASTC_UPLOAD","1",1);
            NSLog(@"AC4 ASTC sidecar: %@",sidecar);}
        Ac4MetalConfig cfg={};
        cfg.max_live_pipelines=set.maxLivePipelines;
        cfg.texture_budget_mb=set.textureBudgetMB;
        cfg.cb_ring_mb=set.cbRingMB;
        cfg.archive_path=archive.UTF8String;
        cfg.msl_dir=msl.UTF8String;
        ac4_metal_init(&cfg);
        /* First-launch bake: recorded keys bundled as pipeline_keys.bin
         * (Ac4PipelineKey array). Absent = on-demand compile + archive
         * fill; bake is resumable via backend .count sidecar. */
        NSString *keysPath=[NSBundle.mainBundle pathForResource:@"pipeline_keys"
                                                         ofType:@"bin"];
        NSData *keys=keysPath?[NSData dataWithContentsOfFile:keysPath]:nil;
        if(keys.length>=sizeof(Ac4PipelineKey)){
            uint32_t n=(uint32_t)(keys.length/sizeof(Ac4PipelineKey));
            NSLog(@"AC4 bake: %u pipeline keys",n);
            ac4_metal_bake_pipelines((const Ac4PipelineKey *)keys.bytes,n,
                                     bake_cb,(__bridge void *)self);
        } else if(self.bakeProgress)
            self.bakeProgress(1.0,@"Pipelines compile on demand");
        if(ac4_guest_mem_init(&g_cpu)!=0){NSLog(@"AC4 guest mem init failed");return;}
        ac4_kernel32_init(&g_cpu,self.gameRoot.UTF8String,self.saveRoot.UTF8String);
        Ac4LoadedImage img;
        if(ac4_load_pe(&g_cpu,exe.UTF8String,&img)!=0){
            NSLog(@"AC4 PE load failed");return;}
        ac4_register_fns(ac4_boot_fns,ac4_boot_fns_count);
        NSLog(@"AC4 boot: %d lifted fns, entry 0x%x",ac4_boot_fns_count,img.entry_va);
        if(img.tls_template_va&&img.tls_template_size)
            ac4_threads_set_tls_template(img.tls_template_va,img.tls_template_size,0);
        ac4_setup_process(&g_cpu,&img,"AC4BFSP.exe");
        Ac4Fn entry=ac4_lookup_fn(img.entry_va);
        if(!entry){NSLog(@"AC4 entry not in closure");return;}
        ac4_tls_cpu=&g_cpu;
        entry(&g_cpu);
        NSLog(@"AC4 entry returned eax=0x%x",g_cpu.eax);
    });
    return YES;}
@end
