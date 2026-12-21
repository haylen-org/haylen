#import "runtime/apple/HaylenNativeViewDrag.h"

#if !TARGET_OS_OSX && !TARGET_OS_TV
#import <UIKit/UIGestureRecognizerSubclass.h>

#include <cmath>

#import "runtime/apple/HaylenNativeViewHost.h"
#import "runtime/apple/NativeViews.hpp"

using haylen::platform::apple::NativeViews;

@implementation HaylenNativeViewDrag {
    __weak HaylenNativeViewHost* host;
    UITouch* finger;
    CGPoint start;
}

- (instancetype)initWithHost:(HaylenNativeViewHost*)value {
    self = [super initWithTarget:nil action:nil];
    host = value;
    self.cancelsTouchesInView = YES;
    self.delaysTouchesBegan = NO;
    self.delaysTouchesEnded = NO;
    return self;
}

// The gestures of the view of the plugin wait until the drag fails, so a map never pans a drag that the GUI takes.
- (BOOL)shouldBeRequiredToFailByGestureRecognizer:(UIGestureRecognizer*)other {
    HaylenNativeViewHost* target = host;
    return target != nil && other.view != nil && other.view != target && [other.view isDescendantOfView:target];
}

- (void)touchesBegan:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    if (finger != nil || touches.count > 1) {
        [self letGo:event];
        return;
    }

    finger = touches.anyObject;
    start = [finger locationInView:nil];
    [host.content touchesBegan:touches withEvent:event];
}

// A drag past the slop along an axis that the GUI drags goes to the GUI, and one along the other axis stays with the view.
- (void)touchesMoved:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    if (finger == nil || ![touches containsObject:finger]) {
        return;
    }

    NSSet<UITouch*>* moved = [NSSet setWithObject:finger];
    [host.content touchesMoved:moved withEvent:event];
    if (self.state != UIGestureRecognizerStatePossible) {
        self.state = UIGestureRecognizerStateChanged;
        return;
    }

    const CGPoint place = [finger locationInView:nil];
    const CGFloat across = place.x - start.x;
    const CGFloat down = place.y - start.y;
    if (std::hypot(across, down) < NativeViews::kSlop) {
        return;
    }

    const BOOL vertical = std::abs(down) >= std::abs(across);
    if (vertical ? host.dragsVertically : host.dragsHorizontally) {
        self.state = UIGestureRecognizerStateBegan;
        return;
    }

    [self letGo:event];
}

- (void)touchesEnded:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    if (finger == nil || ![touches containsObject:finger]) {
        return;
    }

    if (self.state == UIGestureRecognizerStatePossible) {
        [self letGo:event];
        return;
    }

    [host.content touchesEnded:[NSSet setWithObject:finger] withEvent:event];
    finger = nil;
    self.state = UIGestureRecognizerStateEnded;
}

- (void)touchesCancelled:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    if (finger == nil || ![touches containsObject:finger]) {
        return;
    }

    [host.content touchesCancelled:[NSSet setWithObject:finger] withEvent:event];
    finger = nil;
    self.state = self.state == UIGestureRecognizerStatePossible ? UIGestureRecognizerStateFailed : UIGestureRecognizerStateCancelled;
}

// The view of the app hears that the finger it followed is gone, and the finger stays with the view of the plugin.
- (void)letGo:(UIEvent*)event {
    if (finger != nil) {
        [host.content touchesCancelled:[NSSet setWithObject:finger] withEvent:event];
        finger = nil;
    }

    self.state = UIGestureRecognizerStateFailed;
}

- (void)reset {
    [super reset];
    finger = nil;
}

@end
#endif
