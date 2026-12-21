#pragma once

#import <Foundation/Foundation.h>

#import "haylen/platform/apple/HaylenVideoStream.h"

NS_ASSUME_NONNULL_BEGIN

// How a plugin opens a video stream: the layout of the pixels it pushes and the size of the stream until its first frame, 0 by 0 by default.
NS_SWIFT_SENDABLE
NS_SWIFT_NAME(HaylenVideoStream.Options)
@interface HaylenVideoStreamOptions : NSObject

@property(nonatomic, readonly) HaylenVideoStreamFormat format;
@property(nonatomic, readonly) NSInteger width;
@property(nonatomic, readonly) NSInteger height;

- (instancetype)initWithFormat:(HaylenVideoStreamFormat)format width:(NSInteger)width height:(NSInteger)height NS_DESIGNATED_INITIALIZER NS_SWIFT_NAME(init(format:width:height:));
- (instancetype)initWithFormat:(HaylenVideoStreamFormat)format NS_SWIFT_NAME(init(format:));
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

@end

NS_ASSUME_NONNULL_END
