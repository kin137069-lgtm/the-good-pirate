/* Game boot glue (phase 28): same sequence as host boot_main.c,
 * on a background thread, with bundle/save/archive roots wired.
 * First-launch pipeline bake runs before entry when a recorded
 * pipeline_keys.bin is present (bundle or Documents); progress reported to the shell. */
#import <Foundation/Foundation.h>
NS_ASSUME_NONNULL_BEGIN
typedef void (^AC4BakeProgress)(float fraction, NSString *stage);
@interface AC4Game : NSObject
+ (instancetype)shared;
@property (nonatomic, readonly) NSString *gameRoot;   /* bundle game/ (read-only) */
@property (nonatomic, readonly) NSString *saveRoot;   /* Documents/save (writes) */
@property (nonatomic, readonly) NSString *supportRoot;/* AppSupport: archive+logs */
@property (nonatomic, readonly) BOOL running;
@property (nonatomic, copy, nullable) AC4BakeProgress bakeProgress;
/* Idempotent. Returns NO + log if bundle data missing (CI shell-only
 * build) instead of crashing: shell UI stays up for inspection. */
- (BOOL)start;
@end
NS_ASSUME_NONNULL_END
