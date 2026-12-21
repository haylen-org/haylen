#pragma once

#import <Foundation/Foundation.h>

#import "haylen/platform/apple/HaylenAudioStream.h"

NS_ASSUME_NONNULL_BEGIN

// How a plugin opens an audio stream: the sample rate, the channels and the format of the samples it writes, and the room of its ring in frames.
NS_SWIFT_SENDABLE
NS_SWIFT_NAME(HaylenAudioStream.Options)
@interface HaylenAudioStreamOptions : NSObject

@property(nonatomic, readonly) NSInteger sampleRate;
@property(nonatomic, readonly) NSInteger channels;
@property(nonatomic, readonly) HaylenAudioStreamFormat format;
@property(nonatomic, readonly) NSInteger capacity;

- (instancetype)initWithSampleRate:(NSInteger)sampleRate channels:(NSInteger)channels format:(HaylenAudioStreamFormat)format capacity:(NSInteger)capacity NS_DESIGNATED_INITIALIZER NS_SWIFT_NAME(init(sampleRate:channels:format:capacity:));
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

@end

NS_ASSUME_NONNULL_END
