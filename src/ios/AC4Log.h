/* Documents log mirror (phase 42): every AC4Log line goes to NSLog
 * (Xcode console) AND appends to Documents/ac4.log, which Hamza can
 * pull via Files/Finder file sharing after a device test — the same
 * evidence route as the bazomba logs. Boot stages, perf ticks and
 * controller events use this instead of bare NSLog so a dyld/early-
 * boot failure on the phone still leaves a readable trail.
 * AC4LogStart is idempotent and safe from any thread; AC4Log works
 * even if start was never called (opens the file lazily). */
#import <Foundation/Foundation.h>
NS_ASSUME_NONNULL_BEGIN
#ifdef __cplusplus
extern "C" {
#endif
void AC4LogStart(void);
void AC4Log(NSString *format, ...) NS_FORMAT_FUNCTION(1, 2);
void AC4LogBake(NSString *format, ...) NS_FORMAT_FUNCTION(1, 2);
void AC4StageSet(const char *stage);
void AC4CrashInstall(void);
#ifdef __cplusplus
}
#endif
NS_ASSUME_NONNULL_END
