/* RAM/FPS logging (phase 28): phys_footprint vs 2 GB default cap,
 * FPS from backend Present counter. Log lines are the on-device proof
 * format Hamza's numbered tests will quote.
 * Phase 44: os_proc_available_memory() (iOS 15+) added — footprint +
 * available is the effective jetsam limit, so the launch line proves
 * whether the increased-memory-limit entitlement survived re-signing
 * (~2.3 GB on the 4 GB 11 Pro = yes, ~1.2-1.5 GB = dropped, phase 43).
 * avail/limit are appended to the existing line; all phase-28 fields
 * keep their names, order and format. 0 = unknown (pre-iOS 15). */
#import <Foundation/Foundation.h>
NS_ASSUME_NONNULL_BEGIN
@interface AC4Perf : NSObject
+ (uint64_t)physFootprintBytes;
+ (uint64_t)availableMemoryBytes; /* 0 if pre-iOS 15 / unavailable */
+ (void)logLaunchMemory; /* one AC4PERF launch line, shell-only too */
+ (instancetype)shared;
- (void)startWithLogPath:(NSString *)path interval:(NSTimeInterval)sec;
- (void)stop;
@property (nonatomic, readonly) double fps;
@property (nonatomic, readonly) uint64_t footprintBytes;
@property (nonatomic, readonly) uint64_t availableBytes;
@property (nonatomic, readonly) uint64_t memoryLimitBytes; /* fp+avail, 0 if avail unknown */
- (NSString *)line; /* one-line RAM/FPS/pipelines summary */
@end
NS_ASSUME_NONNULL_END
