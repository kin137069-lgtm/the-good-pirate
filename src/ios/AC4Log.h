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
/* Round27: 1 Hz perf heartbeat variant. The synchronous stage write
 * (open+write+fsync+close, plus AC4Log fsync) ran on the MAIN thread
 * every second from perfTick. Heartbeat coalesces onto a serial
 * utility queue instead (drop if one is already pending) and is
 * dropped entirely if a real AC4StageSet superseded it while queued,
 * so a stale heartbeat can never overwrite a newer boot stage.
 * Evidence freshness stays ~1 s; only main-thread cost goes away. */
void AC4StageHeartbeat(const char *stage);
void AC4CrashInstall(void);
/* Phase 68: direct-write stage marker (ac4-marker.log). stderr now
 * goes through a pipe drained by a writer thread, so a kill can
 * lose the buffered tail exactly where it matters; markers are
 * rare/sampled, written + fsynced synchronously, and survive. */
void AC4Marker(const char *format, ...);
/* Phase88 verdict persistence: compact session summary appended
 * + fsynced to Documents/ac4-session.log (tail-capped 32KB) every
 * verdict tick, so an early log grab still tells the gameplay
 * verdict; next launch logs the previous session last line into
 * ac4.log at startup. */
void AC4SessionAppend(NSString *line);
#ifdef __cplusplus
}
#endif
NS_ASSUME_NONNULL_END
