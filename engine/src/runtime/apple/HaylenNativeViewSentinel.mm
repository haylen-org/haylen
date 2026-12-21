#import "runtime/apple/HaylenNativeViewSentinel.h"

#if TARGET_OS_OSX
#import "runtime/apple/HaylenNativeViewHost.h"

@implementation HaylenNativeViewSentinel {
    __weak HaylenNativeViewHost* host;
    BOOL forward;
}

- (instancetype)initWithHost:(HaylenNativeViewHost*)value forward:(BOOL)leavesForward {
    self = [super initWithFrame:NSZeroRect];
    host = value;
    forward = leavesForward;
    return self;
}

- (BOOL)acceptsFirstResponder {
    return YES;
}

- (BOOL)canBecomeKeyView {
    return YES;
}

// The window takes the sentinel as its first responder once this returns, so the host hands the focus on at the next turn of the run loop.
- (BOOL)becomeFirstResponder {
    __weak HaylenNativeViewHost* target = host;
    const BOOL leavesForward = forward;
    dispatch_async(dispatch_get_main_queue(), ^{ [target leaveFocusForward:leavesForward]; });
    return YES;
}

- (NSView*)hitTest:(NSPoint)point {
    return nil;
}

@end
#endif
