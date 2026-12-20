/* Minimal QuartzCore shim for Linux syntax checks ONLY. */
#ifndef AC4_SHIM_QUARTZCORE_H
#define AC4_SHIM_QUARTZCORE_H
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
@protocol CAMetalDrawable <MTLDrawable>
@property (readonly) id<MTLTexture> texture;
@end
@interface CAMetalLayer : NSObject
@property id<MTLDevice> device;
@property MTLPixelFormat pixelFormat;
@property CGSize drawableSize;
@property NSUInteger maximumDrawableCount;
@property BOOL allowsNextDrawableTimeout;
- (id<CAMetalDrawable>)nextDrawable;
@end
#endif
