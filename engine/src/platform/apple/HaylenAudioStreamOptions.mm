#import "haylen/platform/apple/HaylenAudioStreamOptions.h"

@implementation HaylenAudioStreamOptions

- (instancetype)initWithSampleRate:(NSInteger)sampleRate channels:(NSInteger)channels format:(HaylenAudioStreamFormat)format capacity:(NSInteger)capacity {
    self = [super init];
    _sampleRate = sampleRate;
    _channels = channels;
    _format = format;
    _capacity = capacity;
    return self;
}

@end
