#import "AC4Settings.h"
#include <stdlib.h>
static NSString *const kPreset=@"ac4.preset",*kTex=@"ac4.tex",*kScale=@"ac4.scale",
    *kFx=@"ac4.fx",*kFps=@"ac4.fps",*kPerf=@"ac4.perf",*kTouch=@"ac4.touch";
@implementation AC4Settings
+ (instancetype)shared{static AC4Settings*s;static dispatch_once_t o;
    dispatch_once(&o,^{s=[AC4Settings new];});return s;}
+ (uint64_t)physicalMemoryBytes{return NSProcessInfo.processInfo.physicalMemory;}
+ (AC4Preset)autoPresetForPhysicalMemory:(uint64_t)b{
    /* iPhone 11 Pro: 4 GB total -> Low (2 GB app cap). 6 GB -> Medium,
     * 8 GB+ -> High. Thresholds leave OS + jetsam headroom. */
    if(b>=7ULL<<30)return AC4PresetHigh;
    if(b>=5ULL<<30)return AC4PresetMedium;
    return AC4PresetLow;}
- (instancetype)init{if((self=[super init])){
    NSUserDefaults*d=NSUserDefaults.standardUserDefaults;
    if([d objectForKey:kPreset]){ _preset=[d integerForKey:kPreset];
        if(_preset<AC4PresetAuto||_preset>AC4PresetCustom)
            _preset=AC4PresetAuto;
        _textureQuality=[d integerForKey:kTex];_renderScalePct=[d integerForKey:kScale];
        _effectsQuality=[d integerForKey:kFx];_fpsCap=[d integerForKey:kFps];
        /* Round9 clamp persisted values (corrupt/stale defaults
         * fed uint32 casts in metal cfg: tex -1 -> huge). */
        if(_textureQuality<0)_textureQuality=0;
        if(_textureQuality>2)_textureQuality=2;
        if(_effectsQuality<0)_effectsQuality=0;
        if(_effectsQuality>2)_effectsQuality=2;
        if(_renderScalePct<25)_renderScalePct=25; /* phase115 low res floor */
        if(_renderScalePct>100)_renderScalePct=100;
        /* Round9 fpsCap fiction removed: AC4_FPS_CAP had no
         * consumer anywhere (round7 audit); Low claimed 30 but
         * nothing capped. Pacing is present bound2 + drawable
         * pool3 + vsync. Normalise every saved value to 0 =
         * uncapped; do not add a pacing cap (phase86/89/90/92
         * pacing disasters) without device proof. */
        _fpsCap=0; /* in-memory; next save persists (perf/touch not loaded yet here) */
        _showPerfOverlay=[d boolForKey:kPerf];_touchControlsVisible=[d boolForKey:kTouch];
        /* Phase 78 (0.76 Hamza: saved Medium cap3072 on 4GB
         * iPhone 11 Pro, ram1873 gpu1112 pressure12 fps4-9):
         * force the safe Low preset/cap2048 on <5GB devices.
         * Persisted, so the overlay/summary tell the truth.
         * >=5GB devices keep their saved preset exactly. */
        if(AC4Settings.physicalMemoryBytes<(5ULL<<30)&&
           (_preset==AC4PresetMedium||_preset==AC4PresetHigh)){
            _preset=AC4PresetLow;
            [self applyPresetValues:AC4PresetLow];
            [self save]; }
        /* Phase89 UNDO phase86 Low: 0.84-0.86 every launch
         * crashed signal10 at guest-entry/heartbeat presents=0
         * draws0-1, last guest call GFSDK generic, identical
         * with recipes 0/1/1023. Binds (draw) and pacing
         * (present) never exercised; scale50 was the only
         * guest-visible change before the crash point
         * (display/window/swapchain 960x540 vs proven
         * 1152x648 in 0.83). Restore proven Low exactly
         * (scale60/tex1/fx0), overriding saved 50/0, so
         * binds/pacing/recipes finally get judged in scene.
         * Lower quality another way later, one piece at a
         * time, never guest display size first. */
        /* Phase115 (Hamza 2026-12-25: resolution still same,
         * make it low like early BO2 fucked resolution):
         * Low scale 60 -> 33 (640x360 guest display/swap,
         * upscaled present), resolution ALONE: tex1/fx0 and
         * pacing exact proven states, no phase86 combo
         * (960+tex0+MSAA-off+pacing crash). Attachment
         * traffic scales with pixels: ~300MB/pf at 1152x648
         * -> ~93MB/pf at 640x360 by area. */
        if(AC4Settings.physicalMemoryBytes<(5ULL<<30)&&
           self.resolvedPreset==AC4PresetLow&&
           (_renderScalePct!=33||_textureQuality!=1||_effectsQuality!=0)){
            _renderScalePct=33;_textureQuality=1;_effectsQuality=0;[self save]; }
    }else{ _preset=AC4PresetAuto;_showPerfOverlay=YES;_touchControlsVisible=YES;
        [self applyPresetValues:self.resolvedPreset]; }
}return self;}
- (AC4Preset)resolvedPreset{return _preset==AC4PresetAuto
    ?[AC4Settings autoPresetForPhysicalMemory:AC4Settings.physicalMemoryBytes]:_preset;}
- (void)applyPresetValues:(AC4Preset)p{switch(p){
    case AC4PresetHigh:_textureQuality=2;_renderScalePct=100;_effectsQuality=2;_fpsCap=0;break;
    case AC4PresetMedium:_textureQuality=2;_renderScalePct=75;_effectsQuality=1;_fpsCap=0;break;
    default:_textureQuality=1;_renderScalePct=33;_effectsQuality=0;_fpsCap=0;break;}} /* phase115 Low fucked res 640x360 tex1 fx0 */
- (void)applyPreset:(AC4Preset)p{
    /* Round27: out-of-range preset persisted verbatim and only
     * self-healed next launch; clamp like the init path does. */
    if(p<AC4PresetAuto||p>AC4PresetCustom)p=AC4PresetAuto;
    /* Phase 78: same <5GB clamp for overlay picks. */
    if(AC4Settings.physicalMemoryBytes<(5ULL<<30)&&
       (p==AC4PresetMedium||p==AC4PresetHigh)) p=AC4PresetLow;
    _preset=p;
    if(p!=AC4PresetCustom)[self applyPresetValues:self.resolvedPreset];[self save];}
- (void)save{NSUserDefaults*d=NSUserDefaults.standardUserDefaults;
    [d setInteger:_preset forKey:kPreset];[d setInteger:_textureQuality forKey:kTex];
    [d setInteger:_renderScalePct forKey:kScale];[d setInteger:_effectsQuality forKey:kFx];
    [d setInteger:_fpsCap forKey:kFps];[d setBool:_showPerfOverlay forKey:kPerf];
    [d setBool:_touchControlsVisible forKey:kTouch];}
- (uint32_t)appBudgetMB{switch(self.resolvedPreset){
    case AC4PresetHigh:return 4096;case AC4PresetMedium:return 3072;default:return 2048;}}
- (uint32_t)textureBudgetMB{switch(self.resolvedPreset){
    case AC4PresetHigh:return 1536;case AC4PresetMedium:return 1024;default:return 640;}}
/* 0.93 prebuild (Hamza: build all before launch, CPU just
 * uses; quality/FPS over storage/heat): live cap 384 evicted
 * prebuilt recipes (0.92 prebuilt 1293, pipes345 cap384) and
 * forced recreation. Keep every prebuilt pipeline resident. */
- (uint32_t)maxLivePipelines{return 4096;}
- (uint32_t)cbRingMB{return self.resolvedPreset==AC4PresetLow?48:32;} /* phase111 UNDO phase110 96MB exactly: Video54/1.09 ring_full463516 vs 132007, ring_back335807, ram1384 vs 1205, disc309 vs 97; bigger ring fixed nothing */
/* 0.92: Low ring 16MB (5MB/seg) exhausted every cutscene
 * frame in 0.91 (CB ring full x620000 backing-store maps:
 * guest overwrites shared CBs the GPU has not read yet ->
 * glyph-atlas/triangle/blown-light frames in Video_39).
 * 48MB = 16MB/seg; +32MB shared, avail was 392MB. */
- (void)exportEnvironment{
    setenv("AC4_METAL_BACKEND","1",1);
    char b[32];
    snprintf(b,sizeof b,"%u",self.appBudgetMB);setenv("AC4_RAM_BUDGET_MB",b,1);
    snprintf(b,sizeof b,"%ld",(long)self.textureQuality);setenv("AC4_TEX_QUALITY",b,1);
    snprintf(b,sizeof b,"%ld",(long)self.effectsQuality);setenv("AC4_FX_QUALITY",b,1);
    snprintf(b,sizeof b,"%ld",(long)self.fpsCap);setenv("AC4_FPS_CAP",b,1);
    snprintf(b,sizeof b,"%ld",(long)self.renderScalePct);
    setenv("AC4_RENDER_SCALE_PCT",b,1);}
- (NSString *)summary{return [NSString stringWithFormat:
    @"preset %ld (resolved %ld) RAM %.1fGB cap(advisory) %uMB tex %ld scale %ld%% fx %ld fpsCap %ld (uncapped)",
    (long)_preset,(long)self.resolvedPreset,AC4Settings.physicalMemoryBytes/1073741824.0,
    self.appBudgetMB,(long)_textureQuality,(long)_renderScalePct,
    (long)_effectsQuality,(long)_fpsCap];}
@end
