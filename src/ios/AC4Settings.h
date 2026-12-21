/* AC4 iOS quality settings (phase 28).
 * Spec: full-res ASTC in files; quality lives in in-game settings.
 * Default preset fits the 2 GB app cap on iPhone 11 Pro (4 GB device);
 * higher-RAM devices auto-detect a higher starting preset, player can
 * change everything. Values are consumed by the shell (Metal config,
 * drawable size) and exported as env for runtime/graphics config. */
#import <Foundation/Foundation.h>
NS_ASSUME_NONNULL_BEGIN
typedef NS_ENUM(NSInteger, AC4Preset) {
    AC4PresetAuto = 0,   /* resolve from physical RAM at launch */
    AC4PresetLow,        /* 2 GB cap default: 720p, tex mip+1, low fx */
    AC4PresetMedium,     /* ~3 GB budget: 900p, full tex, medium fx */
    AC4PresetHigh,       /* 4 GB+ budget: native res, full tex, high fx */
    AC4PresetCustom
};
@interface AC4Settings : NSObject
@property (nonatomic) AC4Preset preset;          /* as chosen (may be Auto) */
@property (nonatomic, readonly) AC4Preset resolvedPreset;
@property (nonatomic) NSInteger textureQuality;  /* 0 low(mip+2) 1 med(mip+1) 2 full */
@property (nonatomic) NSInteger renderScalePct;  /* 50..100 of native drawable */
@property (nonatomic) NSInteger effectsQuality;  /* 0 low 1 medium 2 high */
@property (nonatomic) NSInteger fpsCap;          /* round9: always 0 uncapped (was fiction, no consumer) */
@property (nonatomic) BOOL showPerfOverlay;
@property (nonatomic) BOOL touchControlsVisible;
+ (instancetype)shared;
+ (uint64_t)physicalMemoryBytes;
+ (AC4Preset)autoPresetForPhysicalMemory:(uint64_t)bytes;
- (void)applyPreset:(AC4Preset)preset;   /* sets fields, persists */
- (void)save;
/* Derived budgets for the resolved preset (MB). */
- (uint32_t)appBudgetMB;        /* 2048 default cap on Low */
- (uint32_t)textureBudgetMB;
- (uint32_t)maxLivePipelines;
- (uint32_t)cbRingMB;
/* Export AC4_* env consumed by runtime/d3d config paths. */
- (void)exportEnvironment;
- (NSString *)summary;
@end
NS_ASSUME_NONNULL_END
