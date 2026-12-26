#import "AC4Game.h"
#import "AC4Settings.h"
#import "AC4Perf.h"
#import "AC4Log.h"
#import "AC4Input.h" /* round9 guest-entry input clear */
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
/* Identity of a pipeline_keys.bin for the bake-done marker: count alone
 * cannot tell a replaced keys file from the baked one. */
static uint64_t ac4_fnv1a(NSData *d){
    const uint8_t *b=(const uint8_t *)d.bytes; uint64_t h=1469598103934665603ull;
    for(NSUInteger i=0;i<d.length;i++){h^=b[i];h*=1099511628211ull;}
    return h;}
static void bake_cb(float f, void *ctx){
    AC4Game *g=(__bridge AC4Game *)ctx;
    AC4LogBake(@"AC4 bake progress %.3f",f);
    if(g.bakeProgress) g.bakeProgress(f, @"Building pipelines");}
static void shader_cb(float f, void *ctx){
    AC4Game *g=(__bridge AC4Game *)ctx;
    if(g.bakeProgress) g.bakeProgress(f, @"Building shaders");}
static void wholegame_cb(float f, void *ctx){
    AC4Game *g=(__bridge AC4Game *)ctx;
    if(g.bakeProgress) g.bakeProgress(f, @"Building whole game textures");}
static void wholegame_resident_cb(float f, void *ctx){
    AC4Game *g=(__bridge AC4Game *)ctx;
    if(g.bakeProgress) g.bakeProgress(f, @"Loading whole game textures");}
@implementation AC4Game{ BOOL _running; }
- (void)bootThreadMain{ [self bootThread]; }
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
    /* Phase 44: before the data check, so even a shell-only first
     * install (before staging ~21.7 GB) logs whether the increased-
     * memory entitlement survived re-signing. See phase43_signing.md. */
    AC4CrashInstall();
    AC4StageSet("launch-memory");
    [AC4Perf logLaunchMemory];
    NSFileManager *fm=NSFileManager.defaultManager;
    for(NSString *d in @[self.saveRoot,self.supportRoot])
        [fm createDirectoryAtPath:d withIntermediateDirectories:YES
                       attributes:nil error:nil];
    /* Phase118 story-seed force-restore, versioned. Proven:
     * guest DID query the seed (save tuple 4/4/6/2/2/0/1 ->
     * 9/9/6/7/7/0/1) but blind autostart took the new-game
     * route and 7 guest writes overwrote the seed; phase115
     * copy-if-absent then never restored it. Now: seed
     * identity (hash+size of both files) in a versioned
     * marker; current Documents/save/{1,2}.save backed up
     * timestamped before any overwrite; overwrite from
     * save_story when marker mismatches, and on EVERY launch
     * until a continue-proven flag exists (guest writes may
     * have replaced the seed again). Flag is only created
     * after phone proof of Continue loading the story, never
     * auto-set here. Identical dst = no backup, no write. */
    { NSString *bundledSave=[NSBundle.mainBundle.bundlePath
          stringByAppendingPathComponent:@"save_story"];
      NSMutableString *seedIdent=[NSMutableString stringWithString:@"v118"];
      BOOL seedPresent=YES;
      for(NSString *name in @[@"1.save",@"2.save"]){
          NSData *d=[NSData dataWithContentsOfFile:
              [bundledSave stringByAppendingPathComponent:name]];
          if(!d.length) seedPresent=NO;
          [seedIdent appendFormat:@" %@=%llu/%016llx",name,
              (unsigned long long)d.length,
              (unsigned long long)ac4_fnv1a(d)]; }
      NSString *marker=[self.saveRoot
          stringByAppendingPathComponent:@".save118-seed-marker"];
      NSString *proven=[self.saveRoot
          stringByAppendingPathComponent:@".save118-continue-proven"];
      BOOL continueProven=[fm fileExistsAtPath:proven];
      NSString *have=[NSString stringWithContentsOfFile:marker
          encoding:NSUTF8StringEncoding error:nil];
      BOOL markerMatch=[have isEqualToString:seedIdent];
      BOOL restore=seedPresent&&(!markerMatch||!continueProven);
      AC4Log(@"AC4 save118: seed_present=%d marker_match=%d "
             "continue_proven=%d restore=%d ident=%@",
             seedPresent,markerMatch,continueProven,restore,seedIdent);
      if(seedPresent) setenv("AC4_STORY_SEED","1",1);
      if(restore){
          NSDateFormatter *df=[NSDateFormatter new];
          df.dateFormat=@"yyyyMMdd-HHmmss";
          NSString *stamp=[df stringFromDate:[NSDate date]];
          NSString *backupDir=nil;
          /* Phase119: marker only after BOTH dst verified
           * equal to seed; phase118 wrote it even when a
           * copy failed, so with continue-proven set a
           * failed restore was never retried. Backup copy
           * failure must abort that file's overwrite, not
           * remove the only current save. */
          BOOL restoreVerified=YES;
          for(NSString *name in @[@"1.save",@"2.save"]){
              NSString *src=[bundledSave
                  stringByAppendingPathComponent:name];
              NSString *dst=[self.saveRoot
                  stringByAppendingPathComponent:name];
              NSData *seed=[NSData dataWithContentsOfFile:src];
              NSData *cur=[NSData dataWithContentsOfFile:dst];
              AC4Log(@"AC4 save118: %@ seed=%llu/%016llx "
                     "cur=%llu/%016llx",name,
                     (unsigned long long)seed.length,
                     (unsigned long long)ac4_fnv1a(seed),
                     (unsigned long long)cur.length,
                     (unsigned long long)ac4_fnv1a(cur));
              if([seed isEqualToData:cur]) continue;
              if(cur.length){
                  if(!backupDir){
                      backupDir=[self.saveRoot
                          stringByAppendingPathComponent:
                          [NSString stringWithFormat:
                              @"backup118-%@",stamp]];
                      int n=1;
                      while([fm fileExistsAtPath:backupDir])
                          backupDir=[self.saveRoot
                              stringByAppendingPathComponent:
                              [NSString stringWithFormat:
                                  @"backup118-%@-%d",stamp,++n]];
                      [fm createDirectoryAtPath:backupDir
                          withIntermediateDirectories:YES
                          attributes:nil error:nil]; }
                  BOOL bok=[fm copyItemAtPath:dst toPath:
                      [backupDir stringByAppendingPathComponent:name]
                      error:nil];
                  AC4Log(@"AC4 save118: backed up %@ to %@ ok=%d",
                         name,backupDir.lastPathComponent,bok);
                  if(!bok){ restoreVerified=NO; continue; } }
              [fm removeItemAtPath:dst error:nil];
              BOOL ok=[fm copyItemAtPath:src toPath:dst error:nil];
              NSData *now=[NSData dataWithContentsOfFile:dst];
              if(!ok||![seed isEqualToData:now])
                  restoreVerified=NO;
              AC4Log(@"AC4 save118: restored %@ ok=%d now=%llu/%016llx",
                     name,ok,(unsigned long long)now.length,
                     (unsigned long long)ac4_fnv1a(now));
          }
          AC4Log(@"AC4 save119: restore_verified=%d marker=%@",
                 restoreVerified,
                 restoreVerified?@"written":@"kept-old-retry-next-launch");
          if(restoreVerified)
              [seedIdent writeToFile:marker atomically:YES
                  encoding:NSUTF8StringEncoding error:nil];
      } }
    NSString *exe=[self.gameRoot stringByAppendingPathComponent:@"AC4BFSP.exe"];
    if(![fm fileExistsAtPath:exe]){
        AC4Log(@"AC4 shell: game data missing at %@ (shell-only build)",exe);
        if(self.bakeProgress)self.bakeProgress(1.0,@"Game data not bundled");
        return NO;}
    _running=YES;
    setenv("AC4_D3D_QUIET","1",1); /* no per-shader stderr spam on device */
    /* Phase 76 (Hamza 0.74: no sound, Video_34 audio track digital
     * silence, zero SubmitSourceBuffer in log): the Wwise callback
     * delivery + AVAudioEngine sink were built phases 32-35 but
     * both env gates defaulted OFF and nothing on iOS set them, so
     * OnVoiceProcessingPassStart never fired, Wwise never submitted
     * PCM and no audio session/engine ever started. Enable both
     * before the boot thread spawns the guest. */
    setenv("AC4_AUDIO_CALLBACK","1",1);
    setenv("AC4_AUDIO_SINK","1",1);
    AC4Log(@"AC4 audio: callback+sink enabled (phase76)");
    [AC4Settings.shared exportEnvironment];
    AC4Log(@"AC4 settings: %@",AC4Settings.shared.summary);
    [AC4Perf.shared startWithLogPath:
        [self.supportRoot stringByAppendingPathComponent:@"ac4-perf.log"] interval:2.0];
    { NSThread *bt=[[NSThread alloc]initWithTarget:self
          selector:@selector(bootThreadMain) object:nil];
      bt.stackSize=64*1024*1024; bt.name=@"AC4Boot"; [bt start]; }
    return YES;}
- (void)bootThread{
        NSString *exe=[self.gameRoot stringByAppendingPathComponent:@"AC4BFSP.exe"];
        AC4StageSet("boot-thread");
        AC4Settings *set=AC4Settings.shared;
        /* Phase83: archive v83 fresh. The v81 archive (0.79) holds
         * a fragment-less pipeline entry; 0.80 serialize still
         * FAILED "expecting fragment stage in pipeline no. 112",
         * so baked pipelines never persisted. Recorded keys carry
         * v81->v83; building (recorded bake + all 14194 shaders,
         * progress + resume) reruns before guest. Phase81: archive
         * v81 forces ALL extracted shaders (forge census, not just captured 1649) + CS pipelines + recorded render keys rebuild before guest; unseen keys compile sync, never async/magenta. Phase 79: typed bake descriptor + census. Phase 78: writeMask remapped
         * (D3D RGB -> Metal R|G|B); version the archive so
         * building recompiles with red writable before guest
         * entry. Recorded keys carried over. MSL unchanged,
         * still bundled in the IPA and winning over Documents. */
        NSString *archive=[self.supportRoot
            stringByAppendingPathComponent:@"ac4-pipelines-v83.mtlarchive"];
        { NSFileManager *fm0=NSFileManager.defaultManager;
          NSString *oldKeys=[[self.supportRoot
              stringByAppendingPathComponent:@"ac4-pipelines-v81.mtlarchive"]
              stringByAppendingString:@".keys"];
          NSString *newKeys=[archive stringByAppendingString:@".keys"];
          if(![fm0 fileExistsAtPath:newKeys]&&
             [fm0 fileExistsAtPath:oldKeys])
              [fm0 copyItemAtPath:oldKeys toPath:newKeys error:nil]; }
        /* Phase 65 (Hamza: "add the msl to the ipa to replace
         * it"): bundled msl wins outright, checked by explicit
         * bundle path so a stale Documents/msl can never override
         * the fixed shaders shipped in this IPA. Documents/msl is
         * only a fallback for shell builds with no bundled msl. */
        NSString *bundledMsl=[NSBundle.mainBundle.bundlePath
            stringByAppendingPathComponent:@"msl"];
        NSString *msl=[NSFileManager.defaultManager
                fileExistsAtPath:bundledMsl] ? bundledMsl
            : ([self resourceOrDocuments:@"msl"] ?: bundledMsl);
        /* Round10 MSL identity invalidation: markers were
         * count+total-bytes (v83) and the archive name never
         * changed, so an MSL content change with the same count
         * (or same total bytes) kept a stale archive whose
         * pipelines were compiled from the OLD shader code --
         * archive lookup keys on descriptor+entry name, not
         * source. Identity = version + count + bytes + FNV of
         * sorted names+sizes + FNV of shader_manifest.txt
         * (content sha256 of the set, when bundled). On change
         * (including first upgrade with no ident file) delete
         * archive + bake/shader markers + resume progress
         * BEFORE metal init/bake; recorded .keys/.recipes are
         * descriptor inputs and stay. Rebuild is then truthful
         * first-launch building, progress+resume as before. */
        NSString *mslIdent=nil;
        { NSFileManager *fmI=NSFileManager.defaultManager;
          NSArray *all=[[fmI contentsOfDirectoryAtPath:msl error:nil]
              sortedArrayUsingSelector:@selector(compare:)];
          uint64_t h=1469598103934665603ull;
          unsigned long long bytes=0; NSUInteger count=0;
          for(NSString *f in all) if([f hasSuffix:@".msl"]){
              count++;
              unsigned long long sz=[fmI attributesOfItemAtPath:
                  [msl stringByAppendingPathComponent:f]
                  error:nil].fileSize;
              bytes+=sz;
              const char *b=f.UTF8String;
              for(size_t i=0;b[i];i++){h^=(uint8_t)b[i];
                  h*=1099511628211ull;}
              h^=sz+0x9e3779b97f4a7c15ull; h*=1099511628211ull; }
          NSData *man=[NSData dataWithContentsOfFile:
              [msl stringByAppendingPathComponent:
                  @"shader_manifest.txt"]];
          uint64_t mh=man?ac4_fnv1a(man):0;
          mslIdent=[NSString stringWithFormat:
              @"v=93r10 n=%lu bytes=%llu ident=%016llx manifest=%016llx\n",
              (unsigned long)count,bytes,
              (unsigned long long)h,(unsigned long long)mh];
          NSString *identPath=[archive stringByAppendingString:
              @".msl-ident"];
          NSString *haveIdent=[NSString stringWithContentsOfFile:
              identPath encoding:NSUTF8StringEncoding error:nil];
          unsigned long long archSz=[fmI attributesOfItemAtPath:
              archive error:nil].fileSize;
          /* Round26: was archSz>0-gated, so an archive deleted/
           * corrupt-removed before this launch left stale
           * markers + shader-build-progress claiming the OLD
           * MSL built; progress resume then skipped rebuilding
           * into the fresh archive. Delete on ident change
           * regardless of archive presence. */
          if(count&&![haveIdent isEqualToString:mslIdent]){
              AC4LogBake(@"AC4 msl identity changed (%@ -> %@): "
                  @"deleting stale archive+markers, rebuild",
                  haveIdent?:@"none",mslIdent);
              for(NSString *suf in @[@"",@".bake-done",@".keys-done",
                      @".count",@".shaders-done",
                      @".shader-build-progress"])
                  [fmI removeItemAtPath:
                      [archive stringByAppendingString:suf]
                      error:nil];
          }
          if(count)
              [mslIdent writeToFile:identPath atomically:YES
                  encoding:NSUTF8StringEncoding error:nil];
          AC4LogBake(@"AC4 msl identity %@",mslIdent); }
        /* ASTC sidecar is env-gated in src/metal/astc_sidecar.c and
           nothing on iOS set it; wire it when the payload is present
           (bundle or Documents). Absent = exact prior placeholder path. */
        AC4StageSet("data-check");
        NSString *sidecar=[self resourceOrDocuments:@"astc_phase38_sidecar.bin"];
        if(sidecar){
            setenv("AC4_ASTC_SIDECAR",sidecar.UTF8String,1);
            setenv("AC4_ASTC_UPLOAD","1",1);
            AC4Log(@"AC4 ASTC sidecar: %@",sidecar);}
        Ac4MetalConfig cfg={};
        cfg.max_live_pipelines=set.maxLivePipelines;
        cfg.texture_budget_mb=set.textureBudgetMB;
        cfg.cb_ring_mb=set.cbRingMB;
        cfg.archive_path=archive.UTF8String;
        cfg.msl_dir=msl.UTF8String;
        cfg.render_scale_pct=(uint32_t)set.renderScalePct;
        cfg.texture_quality=(uint32_t)set.textureQuality;
        cfg.effects_quality=(uint32_t)set.effectsQuality;
        /* Phase88: bundled recipe seed (pipeline_recipes_seed.bin,
         * derived from recorded keys) wins like bundled msl. */
        NSString *seedPath=[self resourceOrDocuments:
            @"pipeline_recipes_seed.bin"];
        cfg.recipes_seed_path=seedPath?seedPath.UTF8String:NULL;
        AC4StageSet("msl-check");
        { NSFileManager *fm2=NSFileManager.defaultManager;
          NSArray *mslFiles=[fm2 contentsOfDirectoryAtPath:msl error:nil];
          AC4LogBake(@"AC4 msl dir=%@ exists=%d files=%lu source=%@",msl,
              [fm2 fileExistsAtPath:msl],(unsigned long)mslFiles.count,
              [msl isEqualToString:bundledMsl]?@"bundled":@"documents"); }
        AC4StageSet("metal-init");
        int metalRc=ac4_metal_init(&cfg);
        AC4LogBake(@"AC4 metal init rc=%d archive=%@",metalRc,archive);
        /* First-launch bake: recorded keys as pipeline_keys.bin
         * (Ac4PipelineKey array), bundle or Documents (phase 42: same
         * fallback as game/msl/sidecar, so a data-less IPA + Documents
         * staging still bakes). Absent = on-demand compile + archive
         * fill; an interrupted bake resumes via the backend .count
         * sidecar. A completed bake writes <archive>.bake-done with
         * the keys identity (count + FNV-1a); later launches with the
         * same keys and a non-empty archive skip the bake entirely
         * instead of re-walking every key (backend resets .count>=n
         * to 0). Changed keys or a missing/empty archive re-bake. */
        NSString *keysPath=[self resourceOrDocuments:@"pipeline_keys.bin"];
        NSData *keys=keysPath?[NSData dataWithContentsOfFile:keysPath]:nil;
        if(keys.length>=sizeof(Ac4PipelineKey)){
            uint32_t n=(uint32_t)(keys.length/sizeof(Ac4PipelineKey));
            NSString *marker=[archive stringByAppendingString:@".bake-done"];
            NSString *want=[NSString stringWithFormat:@"n=%u fnv=%016llx\n",n,
                (unsigned long long)ac4_fnv1a(keys)];
            NSString *have=[NSString stringWithContentsOfFile:marker
                encoding:NSUTF8StringEncoding error:nil];
            unsigned long long archiveSize=[NSFileManager.defaultManager
                attributesOfItemAtPath:archive error:nil].fileSize;
            if(archiveSize>0&&[have isEqualToString:want]){
                AC4Log(@"AC4 bake: skipped, %u keys already baked",n);
                if(self.bakeProgress)self.bakeProgress(1.0,@"Pipelines ready");
            }else{
                AC4StageSet("bake-start");
                AC4LogBake(@"AC4 bake: %u pipeline keys (%@)",n,keysPath);
                int done=ac4_metal_bake_pipelines(
                    (const Ac4PipelineKey *)keys.bytes,n,
                    bake_cb,(__bridge void *)self);
                AC4StageSet("bake-done");
                AC4LogBake(@"AC4 bake: done=%d/%u",done,n);
                /* Round26: marker only when the archive really
                 * persisted; a marker written over an empty/
                 * failed archive later paired with a partial
                 * runtime-serialized archive (non-empty) and
                 * skipped the whole bake. */
                unsigned long long archBaked=[NSFileManager
                    .defaultManager attributesOfItemAtPath:archive
                    error:nil].fileSize;
                if(done>=(int)n&&archBaked>0)
                    [want writeToFile:marker atomically:YES
                             encoding:NSUTF8StringEncoding error:nil];
                /* Round7: bake_pipelines writes <archive>.count
                 * for ANY key list; the recorded-keys countOk
                 * check below read the bundled bake's count
                 * (108) as proof recorded keys (n<=108) baked.
                 * Remove it when the bundled bake ran so countOk
                 * only ever reflects a recorded bake. */
                [[NSFileManager defaultManager] removeItemAtPath:
                    [archive stringByAppendingString:@".count"]
                    error:nil];
            }
        } else if(self.bakeProgress)
            self.bakeProgress(0.0,@"Building shaders");
        /* Phase 74: prebuild last session's recorded pipeline
         * keys (dumped by the backend every 600 presents) during
         * building, before guest entry, so scene pipelines are
         * archive/function-warm instead of compiling mid-load.
         * Marker = keys identity; changed keys re-bake.
         * Phase87 (0.84 log: bake recorded 672/674 repeated
         * ~13s every launch): the marker was only written on
         * done==n, so 2 permanently-failing keys re-baked the
         * other 672 forever. A completed walk with done>0 and
         * a non-empty archive now writes the v87 marker with
         * the real done count (failures stay counted in the
         * log, never hidden); later launches with the same
         * keys identity + non-empty archive skip. First 0.85
         * launch also skips when the archive is non-empty and
         * the backend .count sidecar already covers all n
         * recorded keys (0.84 walked them; archive load
         * failure deletes the file in metal init, so a stale
         * count with a dead archive cannot skip). All 14194
         * shaders still build/skip by their own marker below,
         * unchanged. */
        { NSString *recPath=[archive stringByAppendingString:@".keys"];
          NSData *rec=[NSData dataWithContentsOfFile:recPath];
          if(rec.length>=sizeof(Ac4PipelineKey)){
              uint32_t n=(uint32_t)(rec.length/sizeof(Ac4PipelineKey));
              if(n>4096)n=4096;
              NSString *marker=[archive stringByAppendingString:
                  @".keys-done"];
              NSString *ident=[NSString stringWithFormat:
                  @"v=87 n=%u fnv=%016llx ",n,
                  (unsigned long long)ac4_fnv1a(rec)];
              NSString *have=[NSString stringWithContentsOfFile:marker
                  encoding:NSUTF8StringEncoding error:nil];
              unsigned long long archiveSize=[NSFileManager.defaultManager
                  attributesOfItemAtPath:archive error:nil].fileSize;
              NSString *countTxt=[NSString stringWithContentsOfFile:
                  [archive stringByAppendingString:@".count"]
                  encoding:NSUTF8StringEncoding error:nil];
              BOOL markerOk=archiveSize>0&&have&&
                  [have hasPrefix:ident];
              /* Round26: .count carries no keys identity, so
               * count>=n skipped (and then marker-blessed) a
               * CHANGED recorded-keys set of same/smaller n
               * that was never baked. Marker (ident-bound) is
               * the only skip proof now; count stays logged.
               * Cost: one re-bake for a marker-less upgrade. */
              long countVal=countTxt?[countTxt integerValue]:-1;
              if(markerOk){
                  AC4Log(@"AC4 bake recorded: skipped, %u keys "
                         @"archive=%llu marker=%d count=%ld",n,
                      archiveSize,markerOk?1:0,countVal);
              }else{
                  AC4StageSet("bake-recorded");
                  AC4LogBake(@"AC4 bake recorded: %u keys",n);
                  int done=ac4_metal_bake_pipelines(
                      (const Ac4PipelineKey *)rec.bytes,n,
                      bake_cb,(__bridge void *)self);
                  unsigned long long archAfter=
                      [NSFileManager.defaultManager
                          attributesOfItemAtPath:archive
                          error:nil].fileSize;
                  AC4LogBake(@"AC4 bake recorded: done=%d/%u "
                             @"skipped=%d archive=%llu",done,n,
                      done>=0?(int)n-done:-1,archAfter);
                  if(done>0&&archAfter>0)
                      [[NSString stringWithFormat:
                          @"%@done=%d\n",ident,done]
                          writeToFile:marker atomically:YES
                          encoding:NSUTF8StringEncoding error:nil];
              }
          } }
        /* Phase 62 (Hamza: "make it wait till the building is
         * done"): guest entry waits until EVERY MSL shader is
         * compiled, not just the 108 baked pipeline keys, so no
         * building/loading overlay ever sits over real frames.
         * Marker = msl file count + total bytes; changed msl
         * folder rebuilds. Loading line shows only here. */
        __block int shaderOk=-1; __block NSUInteger shaderN=0;
        { NSFileManager *fm3=NSFileManager.defaultManager;
          NSArray *files=[fm3 contentsOfDirectoryAtPath:msl error:nil];
          unsigned long long bytes=0; NSUInteger count=0;
          for(NSString *f in files) if([f hasSuffix:@".msl"]){
              count++;
              bytes+=[fm3 attributesOfItemAtPath:
                  [msl stringByAppendingPathComponent:f] error:nil].fileSize; }
          NSString *marker=[archive stringByAppendingString:@".shaders-done"];
          /* Phase 65: marker version bumped (bundled fail14 MSL)
           * so the bundled fixed shaders rebuild even where an old
           * Documents/msl build left a matching count/bytes marker. */
          /* Round10: want carries the full MSL identity
           * (manifest content hash when bundled), not v83
           * count+bytes alone. */
          NSString *want=mslIdent?:[NSString stringWithFormat:
              @"v=93r10 n=%lu bytes=%llu\n",
              (unsigned long)count,bytes];
          NSString *have=[NSString stringWithContentsOfFile:marker
              encoding:NSUTF8StringEncoding error:nil];
          unsigned long long archSz7=[NSFileManager.defaultManager
              attributesOfItemAtPath:archive error:nil].fileSize;
          /* Round7: skip never checked the archive; a deleted/
           * corrupt archive (init removes it on load failure)
           * left shaders-done claiming built with nothing
           * persisted, runtime recompiling sync. */
          if(count&&archSz7>0&&[have isEqualToString:want]){
              AC4Log(@"AC4 shader build: skipped, %lu already built",
                  (unsigned long)count);
              shaderOk=(int)count; shaderN=count;
              ac4_metal_note_shaders_built((uint32_t)count); /* phase114 */
              if(self.bakeProgress)self.bakeProgress(1.0,@"Building done");
          }else if(count){
              AC4StageSet("shader-build");
              if(self.bakeProgress)self.bakeProgress(0.0,@"Building shaders");
              int ok=ac4_metal_build_all_shaders(
                  shader_cb,(__bridge void *)self);
              AC4StageSet("shader-build-done");
              AC4LogBake(@"AC4 shader build: ok=%d/%lu fail=%d",ok,
                  (unsigned long)count,(int)count-ok);
              shaderOk=ok; shaderN=count;
              /* Phase82: marker ONLY when every shader really
               * built (0.79 wrote it on ok>0, hiding failures);
               * any fail re-runs next launch (cache/resume make
               * it cheap) and census/verdict tell the count. */
              unsigned long long archBuilt=[NSFileManager
                  .defaultManager attributesOfItemAtPath:archive
                  error:nil].fileSize;
              if(ok>=(int)count&&archBuilt>0)
                  [want writeToFile:marker atomically:YES
                           encoding:NSUTF8StringEncoding error:nil];
              ac4_metal_trim_after_bake();
              if(self.bakeProgress)self.bakeProgress(1.0,@"Building done");
          } }

        /* Phase86 (Hamza: build whole game shaders/files on
         * launch like bazomba): exact runtime pipeline recipes
         * recorded by prior sessions prebuild into the live
         * cache here, after all 14194 shaders and before guest
         * entry. 0.83 compiled 170 scene pipelines sync during
         * the cutscene (sync_pipe 719->889, skip_pipe 355).
         * Phase87 (0.84 first session prebuilt=0): with no exact
         * recipes yet, the backend seeds bounded generic
         * entries from the recorded keys file and archive-warms
         * them, so prebuilt>0 on the first launch too; exact
         * recipes recorded during play replace seeded entries
         * next launch (verdict recipes_seed tells them apart).
         * Phase88 (0.85 exact=1/1 seeded=0/0 seed_file=0): one
         * exact recipe blocked seeding forever and the seeded
         * walk stopped once exact built. Bundled seed file +
         * recorded keys now merge and warm regardless. */
        { AC4StageSet("bake-recipes");
          /* Round10 progress truth: recipes prebuild (exact<=1024
           * + seeded<=1024 function compiles) ran with the label
           * already hidden at Building done 100%. f<0 = label
           * only, no invented percent. */
          if(self.bakeProgress)
              self.bakeProgress(-1.0,@"Building pipelines");
          int pre=ac4_metal_prebuild_recipes();
          AC4LogBake(@"AC4 pipeline recipes prebuilt=%d",pre);
          /* Round7: prebuild repopulates fn_by_fnv (~2x1024
           * functions) after the shader-build trim, retained
           * all session. Trim again (archive/MSL stay warm,
           * pipelines to cap). */
          ac4_metal_trim_after_bake();
          if(self.bakeProgress)self.bakeProgress(1.0,@"Building done");
          AC4StageSet("bake-recipes-done"); }
        /* Phase115 whole-game first-launch build (Hamza
         * 2026-12-25): after all 14194 shaders + CS pipelines
         * + recorded/seeded render pipelines, build EVERY
         * texture (sidecar census) + Metal states + pass
         * template before guest/menu. Real time, progress
         * shown, resumable; marker only on 100% (bad=0).
         * Identity = MSL ident + sidecar bytes + v115, so an
         * upgrade or data change rebuilds truthfully. */
        { AC4StageSet("build-whole-game");
          unsigned long long scBytes=sidecar?
              [NSFileManager.defaultManager
                  attributesOfItemAtPath:sidecar error:nil].fileSize:0;
          NSString *wgMarker=[archive stringByAppendingString:
              @".wholegame-done"];
          NSString *wgWant=[NSString stringWithFormat:
              @"v116 %@sidecar=%llu\n",mslIdent?:@"",scBytes];
          NSString *wgHave=[NSString stringWithContentsOfFile:wgMarker
              encoding:NSUTF8StringEncoding error:nil];
          if(scBytes&&[wgHave isEqualToString:wgWant]){
              /* Phase118: validation marker separate from
               * residency. Marker-skip used to leave wg cache
               * empty every later launch (adoption impossible).
               * Reload budget-capped resident subset with its
               * own progress stage; marker/index untouched. */
              AC4Log(@"AC4 wholegame116: validation skipped, "
                     @"already built; resident reload118");
              AC4StageSet("wholegame-resident-reload");
              if(self.bakeProgress)
                  self.bakeProgress(0.0,@"Loading whole game textures");
              int rr=ac4_metal_reload_whole_game_resident(
                  wholegame_resident_cb,(__bridge void *)self);
              AC4LogBake(@"AC4 wholegame118 resident reload rc=%d",rr);
              if(self.bakeProgress)
                  self.bakeProgress(1.0,@"Building done");
          }else{
              if(self.bakeProgress)
                  self.bakeProgress(0.0,@"Building whole game textures");
              int wg=ac4_metal_build_whole_game(
                  wholegame_cb,(__bridge void *)self);
              AC4LogBake(@"AC4 wholegame116: rc=%d",wg);
              if(wg==1)
                  [wgWant writeToFile:wgMarker atomically:YES
                      encoding:NSUTF8StringEncoding error:nil];
              ac4_metal_trim_after_bake();
              if(self.bakeProgress)
                  self.bakeProgress(1.0,@"Building done");
          }
          AC4StageSet("build-whole-game-done"); }
        /* Phase 79 census (Hamza: log must tell if all files and
         * shaders are there): one capped line, expected/found/
         * missing for game key files, bundled msl, sidecar,
         * pipeline keys. Phase87: expected = truthful base
         * no-DLC package counts (0.84 log forge=22/25 exe=5/1
         * MISSING on a complete base install: 22 base forge =
         * 25 minus the 3 ULC pack forges, and the package
         * ships 5 exe files, not 1). dlc and multi folders stay excluded
         * from the count, so DLC absence is not "missing". */
        { NSFileManager *fm4=NSFileManager.defaultManager;
          NSMutableDictionary *found=[NSMutableDictionary dictionary];
          /* Round15 DLC detection base: dlc_* was excluded
           * silently, so the census could not tell base-only
           * from base+DLC. Count DLC dirs/forges/pck separately;
           * base expected/missing logic unchanged. */
          NSMutableSet *dlcDirs=[NSMutableSet set];
          int dlcForge=0,dlcPck=0;
          NSDirectoryEnumerator *en=[fm4 enumeratorAtPath:self.gameRoot];
          for(NSString *f in en){
              NSString *top=[f componentsSeparatedByString:@"/"].firstObject;
              NSString *ext=f.pathExtension.lowercaseString;
              if([top hasPrefix:@"dlc_"]){ [dlcDirs addObject:top];
                  if([ext isEqualToString:@"forge"]) dlcForge++;
                  if([ext isEqualToString:@"pck"]) dlcPck++;
                  continue; }
              if([top isEqualToString:@"multi"]) continue;
              if(ext.length) found[ext]=@([found[ext] intValue]+1); }
          NSDictionary *exp=@{@"forge":@22,@"pck":@3,@"bk2":@11,
                              @"bik":@24,@"exe":@5};
          NSMutableString *miss=[NSMutableString string];
          for(NSString *k in exp)
              if([found[k] intValue]<[exp[k] intValue])
                  [miss appendFormat:@"%@:%d/%@ ",k,[found[k] intValue],exp[k]];
          NSUInteger mslN=0;
          for(NSString *f in [fm4 contentsOfDirectoryAtPath:msl error:nil])
              if([f hasSuffix:@".msl"]) mslN++;
          /* Phase81: expected MSL count from the bundled forge
           * census manifest, not the old captured-1649 constant. */
          NSUInteger mslExp=1649;
          NSString *censusTxt=[NSString stringWithContentsOfFile:
              [msl stringByAppendingPathComponent:@"shader_census.txt"]
              encoding:NSUTF8StringEncoding error:nil];
          for(NSString *line in [censusTxt componentsSeparatedByString:@"\n"])
              if([line hasPrefix:@"msl="])
                  mslExp=(NSUInteger)[[line substringFromIndex:4] integerValue];
          if(mslN<mslExp)
              [miss appendFormat:@"msl:%lu/%lu ",(unsigned long)mslN,
                  (unsigned long)mslExp];
          unsigned long long sidecarBytes=sidecar?
              [fm4 attributesOfItemAtPath:sidecar error:nil].fileSize:0;
          NSData *rec2=[NSData dataWithContentsOfFile:
              [archive stringByAppendingString:@".keys"]];
          AC4Log(@"AC4CENSUS pkg=%@ dlc_dirs=%lu dlc_forge=%d dlc_pck=%d forge=%d/22 pck=%d/3 "
                 @"bk2=%d/11 bik=%d/24 exe=%d/5 msl=%lu/%lu "
                 @"sidecar=%llu/3008806832 pipekeys=%u recorded=%lu "
                 @"shader_built=%d/%lu shader_fail=%d missing=%@ "
                 @"verdict=%@",
              dlcDirs.count?@"base+dlc":@"base_no_dlc",
              (unsigned long)dlcDirs.count,dlcForge,dlcPck,
              [found[@"forge"] intValue],[found[@"pck"] intValue],
              [found[@"bk2"] intValue],[found[@"bik"] intValue],
              [found[@"exe"] intValue],(unsigned long)mslN,
              (unsigned long)mslExp,
              sidecarBytes,
              keys?(uint32_t)(keys.length/sizeof(Ac4PipelineKey)):0,
              (unsigned long)(rec2.length/sizeof(Ac4PipelineKey)),
              shaderOk,(unsigned long)shaderN,
              shaderOk>=0?(int)shaderN-shaderOk:-1,
              miss.length?miss:@"none",
              (!miss.length&&mslN>=mslExp&&sidecarBytes>=3008806832)?
                  @"ALL_THERE":@"MISSING"); }
        AC4StageSet("guest-mem");
        if(ac4_guest_mem_init(&g_cpu)!=0){AC4Log(@"AC4 guest mem init failed");return;}
        AC4StageSet("kernel32-init");
        ac4_kernel32_init(&g_cpu,self.gameRoot.UTF8String,self.saveRoot.UTF8String);
        Ac4LoadedImage img;
        AC4StageSet("pe-load");
        if(ac4_load_pe(&g_cpu,exe.UTF8String,&img)!=0){
            AC4Log(@"AC4 PE load failed");return;}
        ac4_register_fns(ac4_boot_fns,ac4_boot_fns_count);
        AC4Log(@"AC4 boot: %d lifted fns, entry 0x%x",ac4_boot_fns_count,img.entry_va);
        if(img.tls_template_va&&img.tls_template_size)
            ac4_threads_set_tls_template(img.tls_template_va,img.tls_template_size,0);
        ac4_setup_process(&g_cpu,&img,"AC4BFSP.exe");
        Ac4Fn entry=ac4_lookup_fn(img.entry_va);
        if(!entry){AC4Log(@"AC4 entry not in closure");return;}
        ac4_tls_cpu=&g_cpu;
        setenv("AC4_TRACE_IMPORTS","1",1);
        setenv("AC4_TRACE_IMPORTS_MAX","1000",1);
        setenv("AC4_TRACE_FIRST_CALLS","1000",1);
        AC4StageSet("guest-entry");
        /* Phase89: fsynced session line AT guest entry, so a
         * crash before the first ~10s verdict tick (0.86
         * signal10 presents=0) still leaves this session in
         * ac4-session.log, not only the previous one. One
         * cheap append+fsync, no behaviour change. */
        AC4SessionAppend(@"AC4SESSION guest-entry verdict=WAIT presents=0");
        /* Round9: building-time touches cleared + Uplay cancel
         * suppression clock starts at guest entry (was
         * viewDidLoad; building ate the 30s window). */
        [AC4Input.shared noteGuestEntry];
        entry(&g_cpu);
        AC4Log(@"AC4 entry returned eax=0x%x",g_cpu.eax);
}
@end
