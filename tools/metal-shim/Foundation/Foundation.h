/* Minimal Foundation shim for Linux `clang++ -fsyntax-only` checks of
 * metal_backend_apple.mm ONLY. Never shipped, never linked, not a
 * reimplementation: declarations mirror just the API surface the .mm
 * uses so type/selector errors surface without a Mac. Real builds use
 * the Apple SDK headers. See src/metal/APPLE_BUILD.md. */
#ifndef AC4_SHIM_FOUNDATION_H
#define AC4_SHIM_FOUNDATION_H
#include <stddef.h>
#include <stdint.h>
typedef long NSInteger;
typedef unsigned long NSUInteger;
typedef signed char BOOL;
#ifndef YES
#define YES ((BOOL)1)
#define NO ((BOOL)0)
#endif
#ifndef nil
#define nil nullptr /* shim only: converts to any pointer type */
#endif
typedef struct CGSize { double width, height; } CGSize;
static inline CGSize CGSizeMake(double w, double h) { CGSize s; s.width=w; s.height=h; return s; }

@class NSString, NSError, NSURL;
typedef struct { NSUInteger location, length; } NSRange;
static inline NSRange NSMakeRange(NSUInteger l, NSUInteger n){ NSRange r; r.location=l; r.length=n; return r; }
@interface NSObject
+ (id)alloc;
- (id)init;
@end
@interface NSArray<__covariant ObjectType> : NSObject
@property (readonly) NSUInteger count;
- (ObjectType)objectAtIndexedSubscript:(NSUInteger)idx;
+ (id)arrayWithObjects:(const id *)objects count:(NSUInteger)count;
@end
@interface NSString : NSObject
+ (NSString *)stringWithUTF8String:(const char *)s;
@property (readonly) const char *UTF8String;
- (NSString *)stringByDeletingLastPathComponent;
@end
@interface NSError : NSObject
@property (readonly) NSString *localizedDescription;
@end
@interface NSException : NSObject
@property (readonly) NSString *name, *reason;
@end
@interface NSURL : NSObject
+ (NSURL *)fileURLWithPath:(NSString *)path;
@end
@interface NSFileManager : NSObject
+ (NSFileManager *)defaultManager;
- (BOOL)fileExistsAtPath:(NSString *)path;
- (BOOL)createDirectoryAtPath:(NSString *)path
  withIntermediateDirectories:(BOOL)flag attributes:(id)attrs error:(NSError **)err;
- (BOOL)removeItemAtPath:(NSString *)path error:(NSError **)err;
- (BOOL)removeItemAtPath:(NSString *)path error:(NSError **)err;
@end
#endif
