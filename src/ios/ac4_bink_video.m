/* iOS strong implementation of the pre-translated Bink frame
 * source (phase 60). Decodes build/data/bink_pre/<stem>.mp4
 * (derived locally from the .bik logos with ffmpeg binkvideo ->
 * H.264 yuv420p, frame counts exact, PSNR ~51-53 dB; bundled
 * only into the private IPA, never the public repo) with
 * AVAssetReader and copies Y / cR / cB planes into the guest's
 * registered frame buffers. Any failure returns 0/NULL so
 * bootshims fills TV-range black and logs: never green, never
 * a crash on a missing/corrupt pre-translated file. */
#import <Foundation/Foundation.h>
#import <AVFoundation/AVFoundation.h>
#import <CoreVideo/CoreVideo.h>
#import <CoreMedia/CoreMedia.h>
#include "../runtime/bink_video.h"
#include <string.h>
#include <stdio.h>

@interface AC4BinkVid : NSObject
@property (nonatomic, strong) NSURL *url;
@property (nonatomic, strong) AVAssetReader *reader;
@property (nonatomic, strong) AVAssetReaderTrackOutput *output;
@property (nonatomic, strong) NSLock *lock;
@property (nonatomic) uint32_t w, h, frames, nextFrame; /* 1-based */
@end
@implementation AC4BinkVid
- (BOOL)startReader {
    self.reader = nil; self.output = nil;
    AVURLAsset *asset = [AVURLAsset URLAssetWithURL:self.url options:nil];
    AVAssetTrack *track = [asset tracksWithMediaType:AVMediaTypeVideo].firstObject;
    if (!track) return NO;
    CGSize size = track.naturalSize;
    if ((uint32_t)size.width != self.w || (uint32_t)size.height != self.h) {
        fprintf(stderr, "AC4 binkvid size mismatch %s track %.0fx%.0f guest %ux%u\n",
                self.url.lastPathComponent.UTF8String, size.width, size.height,
                self.w, self.h);
        return NO;
    }
    NSError *err = nil;
    AVAssetReader *reader = [[AVAssetReader alloc] initWithAsset:asset error:&err];
    if (!reader) {
        fprintf(stderr, "AC4 binkvid reader failed %s: %s\n",
                self.url.lastPathComponent.UTF8String,
                err.localizedDescription.UTF8String ?: "?");
        return NO;
    }
    NSDictionary *settings = @{
        (id)kCVPixelBufferPixelFormatTypeKey:
            @(kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange),
        (id)kCVPixelBufferIOSurfacePropertiesKey: @{},
    };
    AVAssetReaderTrackOutput *output =
        [[AVAssetReaderTrackOutput alloc] initWithTrack:track
                                         outputSettings:settings];
    output.alwaysCopiesSampleData = NO;
    if (![reader canAddOutput:output]) return NO;
    [reader addOutput:output];
    if (![reader startReading]) {
        fprintf(stderr, "AC4 binkvid startReading failed %s: %s\n",
                self.url.lastPathComponent.UTF8String,
                reader.error.localizedDescription.UTF8String ?: "?");
        return NO;
    }
    self.reader = reader; self.output = output; self.nextFrame = 1;
    return YES;
}
@end

static NSURL *ac4_binkvid_locate(NSString *stem) {
    NSMutableArray<NSString *> *dirs = [NSMutableArray array];
    NSString *res = NSBundle.mainBundle.resourcePath;
    if (res) [dirs addObject:[res stringByAppendingPathComponent:@"bink_pre"]];
    NSArray<NSString *> *docs = NSSearchPathForDirectoriesInDomains(
        NSDocumentDirectory, NSUserDomainMask, YES);
    for (NSString *d in docs)
        [dirs addObject:[d stringByAppendingPathComponent:@"bink_pre"]];
    for (NSString *dir in dirs) {
        NSString *path = [[dir stringByAppendingPathComponent:stem]
                             stringByAppendingPathExtension:@"mp4"];
        if ([NSFileManager.defaultManager fileExistsAtPath:path])
            return [NSURL fileURLWithPath:path];
    }
    return nil;
}

void *ac4_binkvid_open(const char *guest_path, uint32_t w, uint32_t h,
                       uint32_t frames, uint32_t fps_num,
                       uint32_t fps_den) {
    (void)fps_num; (void)fps_den;
    if (!guest_path || !w || !h) return NULL;
    @autoreleasepool {
        NSString *path = [[NSString stringWithUTF8String:guest_path]
            stringByReplacingOccurrencesOfString:@"\\" withString:@"/"]; /* guest Windows path: lastPathComponent only splits on / (0.59 disclaimer black fallback proved it) */
        NSString *stem = path.lastPathComponent.stringByDeletingPathExtension;
        NSURL *url = stem.length ? ac4_binkvid_locate(stem) : nil;
        if (!url) {
            fprintf(stderr, "AC4 binkvid no pre-translated file for %s "
                            "(black fallback)\n", guest_path);
            return NULL;
        }
        AC4BinkVid *vid = [AC4BinkVid new];
        vid.url = url; vid.w = w; vid.h = h; vid.frames = frames;
        vid.lock = [NSLock new]; vid.nextFrame = 1;
        if (![vid startReader]) return NULL;
        /* Round15 Bink-audio decode proof: report the pre-
         * translated file's audio tracks (count/rate/channels)
         * at open. Video planes are decoded below; movie PCM
         * is not mixed yet, so NO_AUDIO_TRACK vs a real AAC
         * track tells whether the bundled file even carries
         * the soundtrack the guest selected (tracks 0-3). */
        { AVURLAsset *asset = [AVURLAsset URLAssetWithURL:url options:nil];
          NSArray<AVAssetTrack *> *at =
              [asset tracksWithMediaType:AVMediaTypeAudio];
          if (!at.count)
              fprintf(stderr, "AC4 binkvid audio %s NO_AUDIO_TRACK\n",
                      url.lastPathComponent.UTF8String);
          for (AVAssetTrack *t in at) {
              CMFormatDescriptionRef fd =
                  (__bridge CMFormatDescriptionRef)t.formatDescriptions.firstObject;
              const AudioStreamBasicDescription *asbd = fd ?
                  CMAudioFormatDescriptionGetStreamBasicDescription(fd) : NULL;
              fprintf(stderr, "AC4 binkvid audio %s track rate=%.0f ch=%u\n",
                      url.lastPathComponent.UTF8String,
                      asbd ? asbd->mSampleRate : 0,
                      asbd ? (unsigned)asbd->mChannelsPerFrame : 0);
          } }
        fprintf(stderr, "AC4 binkvid open %s -> %s %ux%u frames=%u\n",
                guest_path, url.lastPathComponent.UTF8String, w, h, frames);
        return (void *)CFBridgingRetain(vid);
    }
}

int ac4_binkvid_frame(void *ctx, uint32_t frame_num,
                      uint8_t *y, int32_t y_pitch,
                      uint8_t *cr, int32_t cr_pitch,
                      uint8_t *cb, int32_t cb_pitch,
                      uint32_t w, uint32_t h) {
    if (!ctx || !y || !cr || !cb || frame_num == 0) return 0;
    AC4BinkVid *vid = (__bridge AC4BinkVid *)ctx;
    if (w != vid.w || h != vid.h) return 0;
    if (y_pitch < (int32_t)w || cr_pitch < (int32_t)(w / 2) ||
        cb_pitch < (int32_t)(w / 2)) return 0;
    [vid.lock lock];
    int ok = 0;
    @autoreleasepool {
        if (frame_num < vid.nextFrame && ![vid startReader]) goto done;
        CMSampleBufferRef sample = NULL;
        while (vid.nextFrame <= frame_num) {
            if (sample) { CFRelease(sample); sample = NULL; }
            sample = [vid.output copyNextSampleBuffer];
            if (!sample) break;
            vid.nextFrame++;
        }
        if (!sample) {
            fprintf(stderr, "AC4 binkvid frame %u unavailable (reader "
                            "status %ld, black fallback)\n", frame_num,
                    (long)vid.reader.status);
            goto done;
        }
        CVPixelBufferRef pb = CMSampleBufferGetImageBuffer(sample);
        if (!pb || CVPixelBufferGetPlaneCount(pb) < 2) {
            CFRelease(sample); goto done;
        }
        CVPixelBufferLockBaseAddress(pb, kCVPixelBufferLock_ReadOnly);
        const uint8_t *srcY = CVPixelBufferGetBaseAddressOfPlane(pb, 0);
        size_t srcYPitch = CVPixelBufferGetBytesPerRowOfPlane(pb, 0);
        const uint8_t *srcUV = CVPixelBufferGetBaseAddressOfPlane(pb, 1);
        size_t srcUVPitch = CVPixelBufferGetBytesPerRowOfPlane(pb, 1);
        size_t srcW = CVPixelBufferGetWidthOfPlane(pb, 0);
        size_t srcH = CVPixelBufferGetHeightOfPlane(pb, 0);
        if (srcY && srcUV && srcW >= w && srcH >= h) {
            for (uint32_t row = 0; row < h; row++)
                memcpy(y + (size_t)row * y_pitch,
                       srcY + row * srcYPitch, w);
            /* Biplanar UV is interleaved Cb,Cr; guest planes are
             * separate cR (Cr) and cB (Cb), half width/height. */
            for (uint32_t row = 0; row < h / 2; row++) {
                const uint8_t *uv = srcUV + row * srcUVPitch;
                uint8_t *dcr = cr + (size_t)row * cr_pitch;
                uint8_t *dcb = cb + (size_t)row * cb_pitch;
                for (uint32_t col = 0; col < w / 2; col++) {
                    dcb[col] = uv[2 * col];
                    dcr[col] = uv[2 * col + 1];
                }
            }
            ok = 1;
        }
        CVPixelBufferUnlockBaseAddress(pb, kCVPixelBufferLock_ReadOnly);
        CFRelease(sample);
    }
done:
    [vid.lock unlock];
    return ok;
}

void ac4_binkvid_close(void *ctx) {
    if (!ctx) return;
    AC4BinkVid *vid = (__bridge_transfer AC4BinkVid *)ctx;
    [vid.lock lock];
    [vid.reader cancelReading];
    vid.reader = nil; vid.output = nil;
    [vid.lock unlock];
}
