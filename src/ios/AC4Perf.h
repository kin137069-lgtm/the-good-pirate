/* RAM/FPS logging (phase 28): phys_footprint vs 2 GB default cap,
 * FPS from backend Present counter. Log lines are the on-device proof
 * format Hamza's numbered tests will quote. */
#import <Foundation/Foundation.h>
NS_ASSUME_NONNULL_BEGIN
@interface AC4Perf : NSObject
+ (uint64_t)physFootprintBytes;
+ (instancetype)shared;
- (void)startWithLogPath:(NSString *)path interval:(NSTimeInterval)sec;
- (void)stop;
@property (nonatomic, readonly) double fps;
@property (nonatomic, readonly) uint64_t footprintBytes;
- (NSString *)line; /* one-line RAM/FPS/pipelines summary */
@end
NS_ASSUME_NONNULL_END
