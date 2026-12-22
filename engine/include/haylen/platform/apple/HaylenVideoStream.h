#pragma once

#import <CoreVideo/CoreVideo.h>
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

// The layout of the pixels that native code pushes into a video stream, four bytes per pixel, which the engine turns into `RGBA8`.
typedef NS_ENUM(NSInteger, HaylenVideoStreamFormat) {
    HaylenVideoStreamFormatRGBA8,
    HaylenVideoStreamFormatBGRA8,
} NS_SWIFT_NAME(HaylenVideoStream.Format);

// A video stream of a plugin, such as a camera or a video decoder, which the app draws through `handle:videoStream(name)`. Native code pushes frames from any thread, as pixels or as pixel buffers that the GPU samples without a copy, the stream keeps only the newest one, and the engine shows it in the texture of the stream at the start of a frame, so the texture changes once per frame at most. A frame of another size resizes the texture. Streams belong to the process, so a stream stays valid for good and the app that starts after a restart receives its newest frame.
@interface HaylenVideoStream : NSObject

@property(nonatomic, readonly) HaylenVideoStreamFormat format;

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

// Copies a frame of width by height pixels in the format of the stream, whose rows start stride bytes apart, with its timestamp in seconds. Returns `NO` and logs why for a size that is not positive or a stride shorter than a row.
- (BOOL)pushPixels:(const void*)pixels width:(NSInteger)width height:(NSInteger)height stride:(NSInteger)stride timestamp:(NSTimeInterval)timestamp NS_SWIFT_NAME(push(_:width:height:stride:timestamp:));

// Shows the frame of a pixel buffer over an IOSurface without copying its pixels, such as a frame of the camera, of a video decoder or of a renderer of the plugin, in the pixel format `kCVPixelFormatType_32BGRA` or `kCVPixelFormatType_32RGBA`, or in the 8-bit and 10-bit video in two planes of `kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange`, `kCVPixelFormatType_420YpCbCr8BiPlanarFullRange`, `kCVPixelFormatType_420YpCbCr10BiPlanarVideoRange` and `kCVPixelFormatType_420YpCbCr10BiPlanarFullRange` with the color matrix that the buffer names, whatever the format of the stream. The GPU samples the buffer itself, and the stream holds it until the GPU read it last, so a pool of pixel buffers hands it out again only then. Returns `NO` and logs why for a buffer without an IOSurface or of another pixel format, and the engine reports an error for a buffer that the graphics API of the app does not take.
- (BOOL)pushPixelBuffer:(CVPixelBufferRef)pixelBuffer timestamp:(NSTimeInterval)timestamp NS_SWIFT_NAME(push(_:timestamp:));

@end

NS_ASSUME_NONNULL_END
