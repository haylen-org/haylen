#import "haylen/platform/apple/HaylenVideoStreamOptions.h"

@implementation HaylenVideoStreamOptions

- (instancetype)initWithFormat:(HaylenVideoStreamFormat)format width:(NSInteger)width height:(NSInteger)height {
    self = [super init];
    _format = format;
    _width = width;
    _height = height;
    return self;
}

- (instancetype)initWithFormat:(HaylenVideoStreamFormat)format {
    return [self initWithFormat:format width:0 height:0];
}

@end
