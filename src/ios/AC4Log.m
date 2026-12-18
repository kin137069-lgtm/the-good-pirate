#import "AC4Log.h"
#include <stdarg.h>
#include <pthread.h>

/* Cap the mirror so perf ticks (every 2 s) cannot grow it without
 * bound across launches: past the cap the old file rotates to
 * ac4.prev.log (one generation kept for crash evidence) and a fresh
 * ac4.log starts. Within a launch we only ever append. */
static const unsigned long long kAC4LogCapBytes = 8ull * 1024 * 1024;

static NSFileHandle *g_handle;
static NSDateFormatter *g_stamp;
static BOOL g_started;
static pthread_mutex_t g_mutex = PTHREAD_MUTEX_INITIALIZER;

static NSString *ac4_log_path(NSString *name) {
    NSString *docs = NSSearchPathForDirectoriesInDomains(
        NSDocumentDirectory, NSUserDomainMask, YES).firstObject;
    return docs ? [docs stringByAppendingPathComponent:name] : nil;
}

void AC4LogStart(void) {
    BOOL first = NO;
    pthread_mutex_lock(&g_mutex);
    if (!g_started) {
        first = YES;
        g_started = YES;
        g_stamp = [NSDateFormatter new];
        g_stamp.dateFormat = @"yyyy-MM-dd HH:mm:ss.SSS";
        NSString *path = ac4_log_path(@"ac4.log");
        if (!path) { pthread_mutex_unlock(&g_mutex); return; }
        NSFileManager *fm = NSFileManager.defaultManager;
        NSDictionary *attrs = [fm attributesOfItemAtPath:path error:nil];
        if (attrs.fileSize > kAC4LogCapBytes) {
            NSString *prev = ac4_log_path(@"ac4.prev.log");
            [fm removeItemAtPath:prev error:nil];
            [fm moveItemAtPath:path toPath:prev error:nil];
        }
        if (![fm fileExistsAtPath:path])
            [fm createFileAtPath:path contents:nil attributes:nil];
        g_handle = [NSFileHandle fileHandleForWritingAtPath:path];
        [g_handle seekToEndOfFile];
    }
    pthread_mutex_unlock(&g_mutex);
    if (!first) return;
    NSDictionary *info = NSBundle.mainBundle.infoDictionary;
    AC4Log(@"AC4 launch: %@ %@ (%@)", info[@"CFBundleDisplayName"],
           info[@"CFBundleShortVersionString"], info[@"CFBundleVersion"]);
}

void AC4Log(NSString *format, ...) {
    va_list ap;
    va_start(ap, format);
    NSString *line = [[NSString alloc] initWithFormat:format arguments:ap];
    va_end(ap);
    NSLog(@"%@", line);
    if (!g_started) AC4LogStart();
    pthread_mutex_lock(&g_mutex);
    if (g_handle) {
        NSString *stamped = [NSString stringWithFormat:@"%@ %@\n",
            [g_stamp stringFromDate:[NSDate date]], line];
        @try {
            [g_handle seekToEndOfFile];
            [g_handle writeData:
                [stamped dataUsingEncoding:NSUTF8StringEncoding]];
        } @catch (NSException *e) {
            g_handle = nil; /* disk full / revoked: NSLog still works */
        }
    }
    pthread_mutex_unlock(&g_mutex);
}
