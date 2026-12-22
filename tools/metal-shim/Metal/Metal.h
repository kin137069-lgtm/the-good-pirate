/* Minimal Metal shim for Linux syntax checks ONLY (see Foundation shim).
 * Enum values that the backend relies on numerically mirror the real
 * MTLPixelFormat values already pinned in metal_backend.h. */
#ifndef AC4_SHIM_METAL_H
#define AC4_SHIM_METAL_H
#import <Foundation/Foundation.h>

typedef NSUInteger MTLPixelFormat;
enum { MTLPixelFormatInvalid=0, MTLPixelFormatBGRA8Unorm=80,
       MTLPixelFormatR32Uint=53, MTLPixelFormatR32Sint=54,
       /* ASTC LDR ids verified phase 39 against the MTLPixelFormat
        * enum table (native header binding); Apple TU static_asserts
        * the AC4_MTL_ASTC_* constants against these names so the
        * real SDK build checks them, shim check checks the wiring. */
       MTLPixelFormatASTC_4x4_LDR=204, MTLPixelFormatASTC_5x5_LDR=206,
       MTLPixelFormatASTC_6x6_LDR=208, MTLPixelFormatASTC_8x8_LDR=212,
       MTLPixelFormatASTC_4x4_sRGB=186, MTLPixelFormatASTC_5x5_sRGB=188,
       MTLPixelFormatASTC_6x6_sRGB=190, MTLPixelFormatASTC_8x8_sRGB=194,
       MTLPixelFormatB5G6R5Unorm=40, MTLPixelFormatB5G5R5A1Unorm=41,
       /* round18: asserted names so shim syntax check is clean */
       MTLPixelFormatA8Unorm=1, MTLPixelFormatR8Snorm=12, MTLPixelFormatR8Uint=13, MTLPixelFormatR8Sint=14, MTLPixelFormatR16Snorm=22, MTLPixelFormatR16Uint=23, MTLPixelFormatR16Sint=24, MTLPixelFormatRG8Snorm=32, MTLPixelFormatRG8Uint=33, MTLPixelFormatRG8Sint=34, MTLPixelFormatRG16Unorm=60, MTLPixelFormatRG16Snorm=62, MTLPixelFormatRG16Uint=63, MTLPixelFormatRG16Sint=64, MTLPixelFormatRGBA8Snorm=72, MTLPixelFormatRGBA8Uint=73, MTLPixelFormatRGBA8Sint=74, MTLPixelFormatRGB10A2Unorm=90, MTLPixelFormatRGB10A2Uint=91, MTLPixelFormatRG11B10Float=92, MTLPixelFormatRGB9E5Float=93, MTLPixelFormatRG32Uint=103, MTLPixelFormatRG32Sint=104, MTLPixelFormatRG32Float=105, MTLPixelFormatRGBA16Unorm=110, MTLPixelFormatRGBA16Snorm=112, MTLPixelFormatRGBA16Uint=113, MTLPixelFormatRGBA16Sint=114, MTLPixelFormatRGBA32Uint=123, MTLPixelFormatRGBA32Sint=124, MTLPixelFormatDepth16Unorm=250 };
typedef NSUInteger MTLResourceOptions;
enum { MTLResourceStorageModeShared=0, MTLResourceStorageModePrivate=32 };
typedef NSUInteger MTLStorageMode;
enum { MTLStorageModeShared=0, MTLStorageModePrivate=2 };
typedef NSUInteger MTLTextureUsage;
enum { MTLTextureUsageShaderRead=1, MTLTextureUsageShaderWrite=2,
       MTLTextureUsageRenderTarget=4, MTLTextureUsagePixelFormatView=16 };
typedef NSUInteger MTLTextureType;
enum { MTLTextureType1D=0, MTLTextureType1DArray=1, MTLTextureType2D=2, MTLTextureType2DArray=3, MTLTextureType2DMultisample=4, MTLTextureTypeCube=5, MTLTextureTypeCubeArray=6, MTLTextureType3D=7, MTLTextureType2DMultisampleArray=8 };
typedef NSUInteger MTLPrimitiveType;
enum { MTLPrimitiveTypePoint=0, MTLPrimitiveTypeLine=1, MTLPrimitiveTypeLineStrip=2,
       MTLPrimitiveTypeTriangle=3, MTLPrimitiveTypeTriangleStrip=4 };
typedef NSUInteger MTLIndexType;
enum { MTLIndexTypeUInt16=0, MTLIndexTypeUInt32=1 };
typedef NSUInteger MTLLoadAction;
enum { MTLLoadActionDontCare=0, MTLLoadActionLoad=1, MTLLoadActionClear=2 };
typedef NSUInteger MTLStoreAction;
enum { MTLStoreActionDontCare=0, MTLStoreActionStore=1, MTLStoreActionMultisampleResolve=2 };
typedef NSUInteger MTLBlendFactor;
enum { MTLBlendFactorZero=0, MTLBlendFactorOne=1, MTLBlendFactorSourceColor=2,
       MTLBlendFactorOneMinusSourceColor=3, MTLBlendFactorSourceAlpha=4,
       MTLBlendFactorOneMinusSourceAlpha=5, MTLBlendFactorDestinationColor=6,
       MTLBlendFactorOneMinusDestinationColor=7, MTLBlendFactorDestinationAlpha=8,
       MTLBlendFactorOneMinusDestinationAlpha=9, MTLBlendFactorSourceAlphaSaturated=10,
       MTLBlendFactorBlendColor=11, MTLBlendFactorOneMinusBlendColor=12,
       MTLBlendFactorBlendAlpha=13, MTLBlendFactorOneMinusBlendAlpha=14,
       MTLBlendFactorSource1Color=15, MTLBlendFactorOneMinusSource1Color=16,
       MTLBlendFactorSource1Alpha=17, MTLBlendFactorOneMinusSource1Alpha=18 };
typedef NSUInteger MTLBlendOperation;
enum { MTLBlendOperationAdd=0, MTLBlendOperationSubtract=1,
       MTLBlendOperationReverseSubtract=2, MTLBlendOperationMin=3, MTLBlendOperationMax=4 };
typedef NSUInteger MTLColorWriteMask;
typedef NSUInteger MTLCompareFunction;
enum { MTLCompareFunctionNever=0, MTLCompareFunctionLess=1, MTLCompareFunctionEqual=2,
       MTLCompareFunctionLessEqual=3, MTLCompareFunctionGreater=4,
       MTLCompareFunctionNotEqual=5, MTLCompareFunctionGreaterEqual=6,
       MTLCompareFunctionAlways=7 };
typedef NSUInteger MTLStencilOperation;
enum { MTLStencilOperationKeep=0, MTLStencilOperationZero=1, MTLStencilOperationReplace=2,
       MTLStencilOperationIncrementClamp=3, MTLStencilOperationDecrementClamp=4,
       MTLStencilOperationInvert=5, MTLStencilOperationIncrementWrap=6,
       MTLStencilOperationDecrementWrap=7 };
typedef NSUInteger MTLCullMode;
enum { MTLCullModeNone=0, MTLCullModeFront=1, MTLCullModeBack=2 };
typedef NSUInteger MTLWinding;
enum { MTLWindingClockwise=0, MTLWindingCounterClockwise=1 };
typedef NSUInteger MTLTriangleFillMode;
enum { MTLTriangleFillModeFill=0, MTLTriangleFillModeLines=1 };
typedef NSUInteger MTLSamplerMinMagFilter;
enum { MTLSamplerMinMagFilterNearest=0, MTLSamplerMinMagFilterLinear=1 };
typedef NSUInteger MTLSamplerMipFilter;
enum { MTLSamplerMipFilterNotMipmapped=0, MTLSamplerMipFilterNearest=1,
       MTLSamplerMipFilterLinear=2 };
typedef NSUInteger MTLSamplerAddressMode;
enum { MTLSamplerAddressModeClampToEdge=0, MTLSamplerAddressModeMirrorClampToEdge=1,
       MTLSamplerAddressModeRepeat=2, MTLSamplerAddressModeMirrorRepeat=3,
       MTLSamplerAddressModeClampToZero=4, MTLSamplerAddressModeClampToBorderColor=5 };
typedef NSUInteger MTLSamplerBorderColor;
enum { MTLSamplerBorderColorTransparentBlack=0, MTLSamplerBorderColorOpaqueBlack=1,
       MTLSamplerBorderColorOpaqueWhite=2 };
typedef NSUInteger MTLVertexFormat;
enum { MTLVertexFormatInvalid=0, MTLVertexFormatUChar2=1, MTLVertexFormatUChar4=2,
 MTLVertexFormatChar2=3, MTLVertexFormatChar4=4, MTLVertexFormatUChar2Normalized=5,
 MTLVertexFormatUChar4Normalized=6, MTLVertexFormatChar2Normalized=7,
 MTLVertexFormatChar4Normalized=8, MTLVertexFormatUShort2=9, MTLVertexFormatUShort4=10,
 MTLVertexFormatShort2=11, MTLVertexFormatShort4=12, MTLVertexFormatUShort2Normalized=13,
 MTLVertexFormatUShort4Normalized=14, MTLVertexFormatShort2Normalized=15,
 MTLVertexFormatShort4Normalized=16, MTLVertexFormatHalf2=17, MTLVertexFormatHalf4=18,
 MTLVertexFormatFloat=23, MTLVertexFormatFloat2=24, MTLVertexFormatFloat3=25,
 MTLVertexFormatFloat4=30, MTLVertexFormatInt=26, MTLVertexFormatInt2=27,
 MTLVertexFormatInt3=28, MTLVertexFormatInt4=29, MTLVertexFormatUInt=31,
 MTLVertexFormatUInt2=32, MTLVertexFormatUInt3=33, MTLVertexFormatUInt4=34,
 MTLVertexFormatShort=35, MTLVertexFormatUShort=36,
 MTLVertexFormatShortNormalized=37, MTLVertexFormatUShortNormalized=38,
 MTLVertexFormatHalf=39, MTLVertexFormatChar=40, MTLVertexFormatUChar=41,
 MTLVertexFormatCharNormalized=42, MTLVertexFormatUCharNormalized=43,
 MTLVertexFormatUChar4NormalizedSRGB=44, MTLVertexFormatUInt1010102Normalized=45,
 MTLVertexFormatFloatRG11B10=54, MTLVertexFormatFloatRGB9E5=55, MTLVertexFormatUChar4Normalized_BGRA=49 };
typedef NSUInteger MTLVertexStepFunction;
enum { MTLVertexStepFunctionConstant=0, MTLVertexStepFunctionPerVertex=1, MTLVertexStepFunctionPerInstance=2 };
typedef NSUInteger MTLPipelineOption;

typedef struct { NSUInteger width, height, depth; } MTLSize;
typedef struct { NSUInteger x, y, z; } MTLOrigin;
typedef struct { MTLOrigin origin; MTLSize size; } MTLRegion;
typedef struct { double red, green, blue, alpha; } MTLClearColor;
typedef struct { double originX, originY, width, height, znear, zfar; } MTLViewport;
typedef struct { NSUInteger x, y, width, height; } MTLScissorRect;
static inline MTLSize MTLSizeMake(NSUInteger w, NSUInteger h, NSUInteger d) {
    MTLSize s; s.width=w; s.height=h; s.depth=d; return s; }
static inline MTLOrigin MTLOriginMake(NSUInteger x, NSUInteger y, NSUInteger z) {
    MTLOrigin o; o.x=x; o.y=y; o.z=z; return o; }
static inline MTLRegion MTLRegionMake2D(NSUInteger x, NSUInteger y, NSUInteger w, NSUInteger h) {
    MTLRegion r; r.origin=MTLOriginMake(x,y,0); r.size=MTLSizeMake(w,h,1); return r; }
static inline MTLClearColor MTLClearColorMake(double r, double g, double b, double a) {
    MTLClearColor c; c.red=r; c.green=g; c.blue=b; c.alpha=a; return c; }

@protocol MTLDevice, MTLCommandQueue, MTLCommandBuffer, MTLBuffer, MTLTexture;
@protocol MTLFunction, MTLLibrary, MTLRenderPipelineState, MTLComputePipelineState;
@protocol MTLDepthStencilState, MTLSamplerState, MTLBinaryArchive, MTLDrawable;
@protocol MTLRenderCommandEncoder, MTLComputeCommandEncoder, MTLBlitCommandEncoder;
@class MTLTextureDescriptor, MTLRenderPassDescriptor, MTLRenderPipelineDescriptor;
@class MTLComputePipelineDescriptor, MTLDepthStencilDescriptor, MTLSamplerDescriptor;
@class MTLBinaryArchiveDescriptor, MTLCompileOptions;
typedef void (^MTLCommandBufferHandler)(id<MTLCommandBuffer>);

@protocol MTLBuffer
@property (readonly) NSUInteger length;
@property (readonly) void *contents;
@end
@protocol MTLTexture
@property (readonly) NSUInteger width, height, depth, sampleCount;
@property (readonly) NSUInteger mipmapLevelCount, arrayLength;
@property (readonly) MTLPixelFormat pixelFormat;
@property (readonly) MTLTextureType textureType;
@property (readonly) MTLStorageMode storageMode;
- (void)getBytes:(void *)bytes bytesPerRow:(NSUInteger)row
   bytesPerImage:(NSUInteger)img fromRegion:(MTLRegion)region
     mipmapLevel:(NSUInteger)level slice:(NSUInteger)slice;
- (void)replaceRegion:(MTLRegion)region mipmapLevel:(NSUInteger)level
            withBytes:(const void *)bytes bytesPerRow:(NSUInteger)row;
- (void)replaceRegion:(MTLRegion)region mipmapLevel:(NSUInteger)level
                slice:(NSUInteger)slice withBytes:(const void *)bytes
          bytesPerRow:(NSUInteger)row bytesPerImage:(NSUInteger)image;
- (id<MTLTexture>)newTextureViewWithPixelFormat:(MTLPixelFormat)format;
@end
@class MTLVertexAttribute;
@protocol MTLFunction
@property (readonly) NSArray<MTLVertexAttribute *> *vertexAttributes;
@end
@interface MTLVertexAttribute : NSObject
@property (readonly) NSString *name;
@property (readonly) NSUInteger attributeIndex;
@end
@protocol MTLLibrary
@property (readonly) NSArray<NSString *> *functionNames;
- (id<MTLFunction>)newFunctionWithName:(NSString *)name;
@end
@protocol MTLRenderPipelineState
@end
@protocol MTLComputePipelineState
@property (readonly) NSUInteger maxTotalThreadsPerThreadgroup;
@end
@protocol MTLDepthStencilState
@end
@protocol MTLSamplerState
@end
@protocol MTLDrawable
@end
@protocol MTLBinaryArchive
- (BOOL)addRenderPipelineFunctionsWithDescriptor:(MTLRenderPipelineDescriptor *)d
                                           error:(NSError **)err;
- (BOOL)addComputePipelineFunctionsWithDescriptor:(MTLComputePipelineDescriptor *)d
                                            error:(NSError **)err;
- (BOOL)serializeToURL:(NSURL *)url error:(NSError **)err;
@end
@protocol MTLRenderCommandEncoder
- (void)endEncoding;
- (void)setRenderPipelineState:(id<MTLRenderPipelineState>)s;
- (void)setDepthStencilState:(id<MTLDepthStencilState>)s;
- (void)setStencilReferenceValue:(uint32_t)v;
- (void)setCullMode:(MTLCullMode)m;
- (void)setFrontFacingWinding:(MTLWinding)w;
- (void)setTriangleFillMode:(MTLTriangleFillMode)m;
- (void)setDepthBias:(float)bias slopeScale:(float)slope clamp:(float)clamp;
- (void)setBlendColorRed:(float)r green:(float)g blue:(float)b alpha:(float)a;
- (void)setViewport:(MTLViewport)vp;
- (void)setScissorRect:(MTLScissorRect)sr;
- (void)setVertexBuffer:(id<MTLBuffer>)b offset:(NSUInteger)o atIndex:(NSUInteger)i;
- (void)setFragmentBuffer:(id<MTLBuffer>)b offset:(NSUInteger)o atIndex:(NSUInteger)i;
- (void)setVertexTexture:(id<MTLTexture>)t atIndex:(NSUInteger)i;
- (void)setFragmentTexture:(id<MTLTexture>)t atIndex:(NSUInteger)i;
- (void)setVertexSamplerState:(id<MTLSamplerState>)s atIndex:(NSUInteger)i;
- (void)setFragmentSamplerState:(id<MTLSamplerState>)s atIndex:(NSUInteger)i;
- (void)drawPrimitives:(MTLPrimitiveType)p vertexStart:(NSUInteger)s
           vertexCount:(NSUInteger)n instanceCount:(NSUInteger)inst
          baseInstance:(NSUInteger)base;
- (void)drawIndexedPrimitives:(MTLPrimitiveType)p indexCount:(NSUInteger)n
                    indexType:(MTLIndexType)t indexBuffer:(id<MTLBuffer>)b
            indexBufferOffset:(NSUInteger)o instanceCount:(NSUInteger)inst
                   baseVertex:(NSInteger)bv baseInstance:(NSUInteger)base;
@end
@protocol MTLComputeCommandEncoder
- (void)endEncoding;
- (void)setComputePipelineState:(id<MTLComputePipelineState>)s;
- (void)setBuffer:(id<MTLBuffer>)b offset:(NSUInteger)o atIndex:(NSUInteger)i;
- (void)setTexture:(id<MTLTexture>)t atIndex:(NSUInteger)i;
- (void)setSamplerState:(id<MTLSamplerState>)s atIndex:(NSUInteger)i;
- (void)dispatchThreadgroups:(MTLSize)groups threadsPerThreadgroup:(MTLSize)tg;
@end
@protocol MTLBlitCommandEncoder
- (void)endEncoding;
- (void)copyFromBuffer:(id<MTLBuffer>)s sourceOffset:(NSUInteger)so
              toBuffer:(id<MTLBuffer>)d destinationOffset:(NSUInteger)doff
                  size:(NSUInteger)n;
- (void)copyFromTexture:(id<MTLTexture>)s sourceSlice:(NSUInteger)ss
            sourceLevel:(NSUInteger)sl sourceOrigin:(MTLOrigin)so
             sourceSize:(MTLSize)sz toTexture:(id<MTLTexture>)d
       destinationSlice:(NSUInteger)ds destinationLevel:(NSUInteger)dl
      destinationOrigin:(MTLOrigin)do_;
- (void)copyFromBuffer:(id<MTLBuffer>)s sourceOffset:(NSUInteger)so
     sourceBytesPerRow:(NSUInteger)row sourceBytesPerImage:(NSUInteger)img
            sourceSize:(MTLSize)sz toTexture:(id<MTLTexture>)d
      destinationSlice:(NSUInteger)ds destinationLevel:(NSUInteger)dl
            destinationOrigin:(MTLOrigin)do_;
- (void)copyFromTexture:(id<MTLTexture>)s sourceSlice:(NSUInteger)ss
            sourceLevel:(NSUInteger)sl sourceOrigin:(MTLOrigin)so
             sourceSize:(MTLSize)sz toBuffer:(id<MTLBuffer>)d
      destinationOffset:(NSUInteger)doff destinationBytesPerRow:(NSUInteger)row
  destinationBytesPerImage:(NSUInteger)img;
- (void)generateMipmapsForTexture:(id<MTLTexture>)t;
- (void)fillBuffer:(id<MTLBuffer>)b range:(NSRange)range value:(uint8_t)v;
@end
@protocol MTLCommandBuffer
@property (readonly) NSError *error;
- (id<MTLRenderCommandEncoder>)renderCommandEncoderWithDescriptor:(MTLRenderPassDescriptor *)d;
- (id<MTLComputeCommandEncoder>)computeCommandEncoder;
- (id<MTLBlitCommandEncoder>)blitCommandEncoder;
- (void)addCompletedHandler:(MTLCommandBufferHandler)h;
- (void)presentDrawable:(id<MTLDrawable>)d;
- (void)commit;
- (void)waitUntilCompleted;
@end
@protocol MTLCommandQueue
- (id<MTLCommandBuffer>)commandBuffer;
@end
@protocol MTLDevice
@property (readonly) NSString *name;
- (id<MTLCommandQueue>)newCommandQueue;
- (id<MTLBuffer>)newBufferWithLength:(NSUInteger)n options:(MTLResourceOptions)o;
- (id<MTLBuffer>)newBufferWithBytes:(const void *)p length:(NSUInteger)n
                            options:(MTLResourceOptions)o;
- (id<MTLTexture>)newTextureWithDescriptor:(MTLTextureDescriptor *)d;
- (id<MTLLibrary>)newLibraryWithSource:(NSString *)src
                               options:(MTLCompileOptions *)o error:(NSError **)err;
- (id<MTLRenderPipelineState>)newRenderPipelineStateWithDescriptor:
    (MTLRenderPipelineDescriptor *)d error:(NSError **)err;
- (id<MTLComputePipelineState>)newComputePipelineStateWithDescriptor:
    (MTLComputePipelineDescriptor *)d options:(MTLPipelineOption)o
    reflection:(id *)r error:(NSError **)err;
- (id<MTLDepthStencilState>)newDepthStencilStateWithDescriptor:(MTLDepthStencilDescriptor *)d;
- (id<MTLSamplerState>)newSamplerStateWithDescriptor:(MTLSamplerDescriptor *)d;
- (id<MTLBinaryArchive>)newBinaryArchiveWithDescriptor:(MTLBinaryArchiveDescriptor *)d
                                                 error:(NSError **)err;
- (BOOL)supportsTextureSampleCount:(NSUInteger)n;
@end
#ifdef __cplusplus
extern "C" {
#endif
id<MTLDevice> MTLCreateSystemDefaultDevice(void);
#ifdef __cplusplus
}
#endif

@interface MTLTextureDescriptor : NSObject
+ (MTLTextureDescriptor *)texture2DDescriptorWithPixelFormat:(MTLPixelFormat)f
    width:(NSUInteger)w height:(NSUInteger)h mipmapped:(BOOL)m;
@property MTLTextureType textureType;
@property MTLPixelFormat pixelFormat;
@property NSUInteger width, height, depth, mipmapLevelCount, arrayLength, sampleCount;
@property MTLTextureUsage usage;
@property MTLStorageMode storageMode;
@end
@interface MTLRenderPassAttachmentDescriptor : NSObject
@property id<MTLTexture> texture;
@property id<MTLTexture> resolveTexture;
@property NSUInteger resolveLevel, resolveSlice;
@property MTLLoadAction loadAction;
@property MTLStoreAction storeAction;
@end
@interface MTLRenderPassColorAttachmentDescriptor : MTLRenderPassAttachmentDescriptor
@property MTLClearColor clearColor;
@end
@interface MTLRenderPassDepthAttachmentDescriptor : MTLRenderPassAttachmentDescriptor
@property double clearDepth;
@end
@interface MTLRenderPassStencilAttachmentDescriptor : MTLRenderPassAttachmentDescriptor
@property uint32_t clearStencil;
@end
@interface MTLRenderPassColorAttachmentDescriptorArray : NSObject
- (MTLRenderPassColorAttachmentDescriptor *)objectAtIndexedSubscript:(NSUInteger)i;
@end
@interface MTLRenderPassDescriptor : NSObject
+ (MTLRenderPassDescriptor *)renderPassDescriptor;
@property (readonly) MTLRenderPassColorAttachmentDescriptorArray *colorAttachments;
@property (readonly) MTLRenderPassDepthAttachmentDescriptor *depthAttachment;
@property (readonly) MTLRenderPassStencilAttachmentDescriptor *stencilAttachment;
@end
@interface MTLRenderPipelineColorAttachmentDescriptor : NSObject
@property MTLPixelFormat pixelFormat;
@property BOOL blendingEnabled;
@property MTLBlendFactor sourceRGBBlendFactor, destinationRGBBlendFactor;
@property MTLBlendFactor sourceAlphaBlendFactor, destinationAlphaBlendFactor;
@property MTLBlendOperation rgbBlendOperation, alphaBlendOperation;
@property MTLColorWriteMask writeMask;
@end
@interface MTLRenderPipelineColorAttachmentDescriptorArray : NSObject
- (MTLRenderPipelineColorAttachmentDescriptor *)objectAtIndexedSubscript:(NSUInteger)i;
@end
@interface MTLVertexAttributeDescriptor : NSObject
@property MTLVertexFormat format;
@property NSUInteger offset, bufferIndex;
@end
@interface MTLVertexBufferLayoutDescriptor : NSObject
@property NSUInteger stride, stepRate;
@property MTLVertexStepFunction stepFunction;
@end
@interface MTLVertexAttributeDescriptorArray : NSObject
- (MTLVertexAttributeDescriptor *)objectAtIndexedSubscript:(NSUInteger)i;
@end
@interface MTLVertexBufferLayoutDescriptorArray : NSObject
- (MTLVertexBufferLayoutDescriptor *)objectAtIndexedSubscript:(NSUInteger)i;
@end
@interface MTLVertexDescriptor : NSObject
+ (MTLVertexDescriptor *)vertexDescriptor;
@property (readonly) MTLVertexAttributeDescriptorArray *attributes;
@property (readonly) MTLVertexBufferLayoutDescriptorArray *layouts;
@end
@interface MTLRenderPipelineDescriptor : NSObject
@property id<MTLFunction> vertexFunction, fragmentFunction;
@property NSUInteger rasterSampleCount;
@property BOOL alphaToCoverageEnabled;
@property (readonly) MTLRenderPipelineColorAttachmentDescriptorArray *colorAttachments;
@property MTLPixelFormat depthAttachmentPixelFormat, stencilAttachmentPixelFormat;
@property MTLVertexDescriptor *vertexDescriptor;
@property NSArray<id<MTLBinaryArchive>> *binaryArchives;
@end
@interface MTLComputePipelineDescriptor : NSObject
@property id<MTLFunction> computeFunction;
@property NSArray<id<MTLBinaryArchive>> *binaryArchives;
@end
@interface MTLStencilDescriptor : NSObject
@property MTLStencilOperation stencilFailureOperation, depthFailureOperation;
@property MTLStencilOperation depthStencilPassOperation;
@property MTLCompareFunction stencilCompareFunction;
@property uint32_t readMask, writeMask;
@end
@interface MTLDepthStencilDescriptor : NSObject
@property MTLCompareFunction depthCompareFunction;
@property BOOL depthWriteEnabled;
@property MTLStencilDescriptor *frontFaceStencil, *backFaceStencil;
@end
@interface MTLSamplerDescriptor : NSObject
@property MTLSamplerMinMagFilter minFilter, magFilter;
@property MTLSamplerMipFilter mipFilter;
@property MTLSamplerAddressMode sAddressMode, tAddressMode, rAddressMode;
@property float lodMinClamp, lodMaxClamp;
@property NSUInteger maxAnisotropy;
@property MTLCompareFunction compareFunction;
@property MTLSamplerBorderColor borderColor;
@end
@interface MTLBinaryArchiveDescriptor : NSObject
@property NSURL *url;
@end
@interface MTLCompileOptions : NSObject
@end
#endif
