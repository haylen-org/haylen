#import "runtime/apple/HaylenNativeViewsLayer.h"

#include "runtime/NativeWindow.hpp"
#import "runtime/apple/HaylenNativeViewHost.h"

@implementation HaylenNativeViewsLayer {
    NSMutableDictionary<NSNumber*, HaylenNativeViewHost*>* hosts;
    NSMapTable<id, NSNumber*>* orders;
}

- (instancetype)initWithFrame:(CGRect)frame {
    self = [super initWithFrame:frame];
    hosts = [NSMutableDictionary dictionary];
    orders = [NSMapTable weakToStrongObjectsMapTable];
    self.translatesAutoresizingMaskIntoConstraints = NO;
#if !TARGET_OS_OSX
    self.accessibilityElements = @[];
#endif
    return self;
}

// The layer lies right over the view that the GPU device draws into, which the window made before the runtime covers its content, and the runtime lays the elements of screen readers and the overlay of the plugins over it afterwards.
#if TARGET_OS_OSX
- (void)attachToView:(NSView*)host {
#else
- (void)attachToView:(UIView*)host {
#endif
    [host addSubview:self];
    _content = host;
    [NSLayoutConstraint activateConstraints:@[
        [self.leftAnchor constraintEqualToAnchor:host.leftAnchor],
        [self.rightAnchor constraintEqualToAnchor:host.rightAnchor],
        [self.topAnchor constraintEqualToAnchor:host.topAnchor],
        [self.bottomAnchor constraintEqualToAnchor:host.bottomAnchor],
    ]];
}

- (CGFloat)pixelsPerPoint {
    if (!self.output) {
        return haylen::platform::NativeWindow::getScale();
    }

#if TARGET_OS_OSX
    return self.window != nil ? self.window.backingScaleFactor : 1.0;
#else
    return self.window != nil ? self.traitCollection.displayScale : 1.0;
#endif
}

- (void)addHost:(HaylenNativeViewHost*)host {
    hosts[@(host.viewId)] = host;
}

- (void)removeHost:(HaylenNativeViewHost*)host {
    [hosts removeObjectForKey:@(host.viewId)];
    [self removeChild:host];
}

- (HaylenNativeViewHost*)findHost:(std::uint64_t)identifier {
    return hosts[@(identifier)];
}

- (NSArray<HaylenNativeViewHost*>*)allHosts {
    return hosts.allValues;
}

// The children stay sorted by their orders, so a child goes right after the last child of a lower order.
#if TARGET_OS_OSX
- (void)placeChild:(NSView*)child order:(std::uint64_t)order {
#else
- (void)placeChild:(UIView*)child order:(std::uint64_t)order {
#endif
    NSNumber* known = [orders objectForKey:child];
    if (known != nil && known.unsignedLongLongValue == order && child.superview == self) {
        return;
    }

    [orders setObject:@(order) forKey:child];
    [child removeFromSuperview];
    NSUInteger index = 0;
    for (id sibling in self.subviews) {
        if ([orders objectForKey:sibling].unsignedLongLongValue > order) {
            break;
        }

        ++index;
    }

#if TARGET_OS_OSX
    if (index < self.subviews.count) {
        [self addSubview:child positioned:NSWindowBelow relativeTo:self.subviews[index]];
    } else {
        [self addSubview:child];
    }
#else
    [self insertSubview:child atIndex:static_cast<NSInteger>(index)];
#endif
}

#if TARGET_OS_OSX
- (void)removeChild:(NSView*)child {
#else
- (void)removeChild:(UIView*)child {
#endif
    [orders removeObjectForKey:child];
    [child removeFromSuperview];
}

#if TARGET_OS_OSX
- (BOOL)isFlipped {
    return YES;
}

- (NSView*)hitTest:(NSPoint)point {
    NSView* hit = [super hitTest:point];
    return hit == self ? nil : hit;
}

- (NSArray*)accessibilityChildren {
    return @[];
}
#else
- (UIView*)hitTest:(CGPoint)point withEvent:(UIEvent*)event {
    UIView* hit = [super hitTest:point withEvent:event];
    return hit == self ? nil : hit;
}
#endif

@end
