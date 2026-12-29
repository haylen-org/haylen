#import "runtime/apple/HaylenNativeViewHost.h"

#import <QuartzCore/QuartzCore.h>

#include <array>
#include <cmath>
#include <memory>
#include <numbers>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "runtime/NativeWindow.hpp"
#import "runtime/apple/Bridge.hpp"
#import "runtime/apple/HaylenNativeViewsLayer.h"
#import "runtime/apple/HaylenViewRequest+Runtime.h"
#import "runtime/apple/Strings.hpp"
#if TARGET_OS_OSX
#import "runtime/apple/HaylenNativeViewSentinel.h"
#elif !TARGET_OS_TV
#import "runtime/apple/HaylenNativeViewDrag.h"
#endif

using haylen::platform::BoundaryGuard;
using haylen::platform::NativeViewClient;
using haylen::platform::NativeViewsClient;
using haylen::platform::NativeWindow;
using haylen::platform::apple::Strings;

#if !TARGET_OS_OSX && !TARGET_OS_TV
@interface HaylenNativeViewHost () <UIGestureRecognizerDelegate>
@end
#endif

@implementation HaylenNativeViewHost {
    haylen::core::ContractCallback listener;
    __weak HaylenNativeViewsLayer* views;
    NativeViewsClient::Mode mode;
    NativeViewsClient::Interaction interaction;
    BOOL focusable;
    NSDictionary<NSString*, id>* params;
    HaylenViewRequest* request;
    id<HaylenView> shown;
#if TARGET_OS_OSX
    NSView* inner;
    HaylenNativeViewSentinel* before;
    HaylenNativeViewSentinel* after;
    __weak NSWindow* watched;
#else
    UIView* inner;
    BOOL focusAsked;
    BOOL releasing;
#endif
    CAShapeLayer* corners;
    std::vector<CGRect> regions;
    BOOL visible;
    BOOL holdsFocus;
    BOOL failed;
}

- (instancetype)initWithOptions:(const NativeViewsClient::Options&)options events:(HaylenCallback)events layer:(HaylenNativeViewsLayer*)layer {
    self = [super initWithFrame:CGRectZero];
    _viewId = options.id;
    listener = haylen::core::ContractCallback(events);
    views = layer;
    mode = options.mode;
    interaction = options.interaction;
    focusable = options.focusable ? YES : NO;
    id values = haylen::platform::apple::Bridge::fromJson(options.params);
    params = [values isKindOfClass:NSDictionary.class] ? values : @{};
    self.hidden = YES;
    corners = [CAShapeLayer layer];

#if TARGET_OS_OSX
    self.wantsLayer = YES;
    self.layer.masksToBounds = YES;
    inner = [[NSView alloc] initWithFrame:NSZeroRect];
    inner.wantsLayer = YES;
#else
    self.clipsToBounds = YES;
    inner = [[UIView alloc] initWithFrame:CGRectZero];
    inner.layer.anchorPoint = CGPointZero;
#endif
    [self addSubview:inner];

#if !TARGET_OS_OSX && !TARGET_OS_TV
    if (interaction == NativeViewsClient::Interaction::Cooperative) {
        [self addGestureRecognizer:[[HaylenNativeViewDrag alloc] initWithHost:self]];
    }

    // A tap on a view that takes the focus gives the focus of its GUI to its node, as a tap on a field of the GUI does.
    if (focusable) {
        UITapGestureRecognizer* tap = [[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(tapped)];
        tap.cancelsTouchesInView = NO;
        tap.delegate = self;
        [self addGestureRecognizer:tap];
    }
#endif
    return self;
}

- (void)startWithFactory:(HaylenViewFactory)factory plugin:(NSString*)plugin name:(NSString*)name {
    __weak HaylenNativeViewHost* weakSelf = self;
    dispatch_async(dispatch_get_main_queue(), ^{ [weakSelf runFactory:factory plugin:plugin name:name]; });
}

- (void)runFactory:(HaylenViewFactory)factory plugin:(NSString*)plugin name:(NSString*)name {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        if (!listener.isPresent()) {
            return;
        }

        if (factory == nil) {
            [self fail:[NSString stringWithFormat:@"The plugin \"%@\" added no native view named \"%@\" on this platform.", plugin, name] code:"notFound"];
            return;
        }

        NSString* named = Strings::toNSString(haylen::core::EnumNames<NativeViewsClient::Mode>::name(mode));
        NSString* taken = Strings::toNSString(haylen::core::EnumNames<NativeViewsClient::Interaction>::name(interaction));
        request = [[HaylenViewRequest alloc] initWithHost:self viewId:self.viewId params:params mode:named interaction:taken focusable:focusable];
        shown = factory(request);
        if (shown == nil && !failed) {
            [self fail:[NSString stringWithFormat:@"The factory of the native view \"%@\" of the plugin \"%@\" made no view and gave no reason.", name, plugin]];
            return;
        }

        if (shown == nil || mode != NativeViewsClient::Mode::Layered) {
            return;
        }

        if (![shown respondsToSelector:@selector(view)]) {
            [self fail:[NSString stringWithFormat:@"The native view \"%@\" of the plugin \"%@\" gives no view, which a view of the \"layered\" mode needs.", name, plugin]];
            return;
        }

        [self hold:shown.view];
        [self report:NativeViewsClient::Event{.kind = NativeViewsClient::EventKind::Ready}];
    });
    // clang-format on
}

// The view of the plugin fills the node, and on a Mac it lies between two sentinels of the key view loop, which tell that Tab or Shift and Tab left it.
#if TARGET_OS_OSX
- (void)hold:(NSView*)view {
    view.frame = inner.bounds;
    view.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    [inner addSubview:view];
    before = [[HaylenNativeViewSentinel alloc] initWithHost:self forward:NO];
    after = [[HaylenNativeViewSentinel alloc] initWithHost:self forward:YES];
    [inner addSubview:before];
    [inner addSubview:after];
    before.nextKeyView = view;
    view.nextKeyView = after;
}
#else
- (void)hold:(UIView*)view {
    view.frame = inner.bounds;
    view.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    [inner addSubview:view];
}
#endif

- (void)fail:(NSString*)message {
    [self fail:message code:{}];
}

- (void)fail:(NSString*)message code:(std::string_view)code {
    failed = YES;
    const std::string sentence = message.UTF8String;
    [self report:NativeViewsClient::Event{.kind = NativeViewsClient::EventKind::Failed, .code = code, .message = sentence}];
}

- (void)report:(const NativeViewsClient::Event&)event {
    if (!listener.isPresent()) {
        return;
    }

    const HaylenPlatformNativeViewsEvent arguments = NativeViewsClient::Event::toC(event);
    listener.invoke(arguments.header);
}

// A view of the `stream` mode shows only as the picture that its node draws, so its host stays hidden and tells the view only whether it shows.
- (void)place:(const NativeViewClient::Frame&)frame {
    if (frame.visible != (visible == YES)) {
        visible = frame.visible ? YES : NO;
        if ([shown respondsToSelector:@selector(setVisible:)]) {
            [shown setVisible:visible];
        }
    }

    if (mode != NativeViewsClient::Mode::Layered) {
        return;
    }

    const CGFloat scale = [self pixelsPerPoint];
    _dragsHorizontally = frame.dragsHorizontally ? YES : NO;
    _dragsVertically = frame.dragsVertically ? YES : NO;
    regions.clear();
    for (const HaylenRect& region : frame.touchRegions) {
        regions.push_back(CGRectMake(region.x / scale, region.y / scale, region.width / scale, region.height / scale));
    }

    // The clip lies on whole pixels, and the node inside it on whole pixels too while its transform keeps the axes.
    const CGFloat clipLeft = std::round(frame.clip.x);
    const CGFloat clipTop = std::round(frame.clip.y);
    const CGRect clip = CGRectMake(clipLeft / scale, clipTop / scale, (std::round(frame.clip.x + frame.clip.width) - clipLeft) / scale, (std::round(frame.clip.y + frame.clip.height) - clipTop) / scale);
    const bool keepsAxes = frame.linear.y == 0.0F && frame.linear.z == 0.0F;
    const CGFloat left = (frame.linear.x * frame.rect.x) + (frame.linear.z * frame.rect.y) + frame.translation.x;
    const CGFloat top = (frame.linear.y * frame.rect.x) + (frame.linear.w * frame.rect.y) + frame.translation.y;
    const CGPoint origin = CGPointMake(((keepsAxes ? std::round(left) : left) - clipLeft) / scale, ((keepsAxes ? std::round(top) : top) - clipTop) / scale);
    const CGSize size = CGSizeMake(frame.rect.width / scale, frame.rect.height / scale);

    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    self.frame = clip;
    self.hidden = !visible;
#if TARGET_OS_OSX
    self.alphaValue = frame.opacity;
    [self placeInner:frame origin:origin size:size];
#else
    self.alpha = frame.opacity;
    inner.bounds = CGRectMake(0.0, 0.0, size.width, size.height);
    inner.layer.position = origin;
    inner.layer.affineTransform = CGAffineTransformMake(frame.linear.x, frame.linear.y, frame.linear.z, frame.linear.w, 0.0, 0.0);
#endif
    [self roundCorners:frame.radii scale:scale size:size];
    [CATransaction commit];

    [views placeChild:self order:static_cast<std::uint64_t>(frame.layer) * 2];
}

- (CGFloat)pixelsPerPoint {
    return [views pixelsPerPoint];
}

#if TARGET_OS_OSX
// AppKit keeps the geometry of the layers of its views, so the view of the node takes the scale of its transform through its frame and its bounds and the rotation through the rotation of its frame about the center of the node, which leaves out a shear and a mirror.
- (void)placeInner:(const NativeViewClient::Frame&)frame origin:(CGPoint)origin size:(CGSize)size {
    const CGFloat scaleX = std::hypot(frame.linear.x, frame.linear.y);
    const CGFloat scaleY = scaleX > 0.0 ? std::abs((frame.linear.x * frame.linear.w) - (frame.linear.y * frame.linear.z)) / scaleX : 0.0;
    const CGFloat angle = std::atan2(frame.linear.y, frame.linear.x);
    const CGPoint center = CGPointMake(origin.x + ((frame.linear.x * size.width) + (frame.linear.z * size.height)) / 2.0, origin.y + ((frame.linear.y * size.width) + (frame.linear.w * size.height)) / 2.0);
    const CGSize scaled = CGSizeMake(size.width * scaleX, size.height * scaleY);
    inner.frameCenterRotation = 0.0;
    inner.frame = CGRectMake(center.x - (scaled.width / 2.0), center.y - (scaled.height / 2.0), scaled.width, scaled.height);
    inner.boundsSize = size;
    inner.frameCenterRotation = angle * 180.0 / std::numbers::pi;
}

- (BOOL)isFlipped {
    return YES;
}
#endif

// The rounded corners of the node mask its view. The radii run from the top left clockwise, and the path takes them at the corners of the bounds of the layer in its order, from the origin, which lies at the top left on UIKit and at the bottom left of the bottom-up layers of AppKit.
- (void)roundCorners:(haylen::math::Vec4)radii scale:(CGFloat)scale size:(CGSize)size {
    if (radii.x <= 0.0F && radii.y <= 0.0F && radii.z <= 0.0F && radii.w <= 0.0F) {
        inner.layer.mask = nil;
        return;
    }

#if TARGET_OS_OSX
    const std::array<CGFloat, 4> around{radii.w / scale, radii.z / scale, radii.y / scale, radii.x / scale};
#else
    const std::array<CGFloat, 4> around{radii.x / scale, radii.y / scale, radii.z / scale, radii.w / scale};
#endif
    const CGFloat width = size.width;
    const CGFloat height = size.height;
    const std::unique_ptr<CGPath, void (*)(CGPathRef)> path(CGPathCreateMutable(), &CGPathRelease);
    CGPathMoveToPoint(path.get(), nullptr, around[0], 0.0);
    CGPathAddArcToPoint(path.get(), nullptr, width, 0.0, width, height, around[1]);
    CGPathAddArcToPoint(path.get(), nullptr, width, height, 0.0, height, around[2]);
    CGPathAddArcToPoint(path.get(), nullptr, 0.0, height, 0.0, 0.0, around[3]);
    CGPathAddArcToPoint(path.get(), nullptr, 0.0, 0.0, width, 0.0, around[0]);
    CGPathCloseSubpath(path.get());
    corners.frame = CGRectMake(0.0, 0.0, width, height);
    corners.path = path.get();
    inner.layer.mask = corners;
}

- (void)setParams:(NSDictionary<NSString*, id>*)values {
    params = values;
    if (shown == nil) {
        return;
    }

    if (![shown respondsToSelector:@selector(setParams:)]) {
        [self fail:@"The view takes no parameters once it is made."];
        return;
    }

    [shown setParams:values];
}

- (void)pointer:(NSDictionary<NSString*, id>*)event {
    if ([shown respondsToSelector:@selector(pointer:)]) {
        [shown pointer:event];
    }
}

- (void)key:(NSDictionary<NSString*, id>*)event {
    if ([shown respondsToSelector:@selector(key:)]) {
        [shown key:event];
    }
}

- (void)text:(NSString*)text {
    if ([shown respondsToSelector:@selector(text:)]) {
        [shown text:text];
    }
}

- (void)close {
#if !TARGET_OS_OSX
    [self returnKeys];
#endif
    if ([shown respondsToSelector:@selector(releaseView)]) {
        [shown releaseView];
    }

    shown = nil;
    [request detach];
    request = nil;
    listener.release();
#if TARGET_OS_OSX
    [self watchWindow:nil];
#endif
    [views removeHost:self];
}

- (void)closeWithOutput {
#if !TARGET_OS_OSX
    [self returnKeys];
#endif
    if ([shown respondsToSelector:@selector(releaseView)]) {
        [shown releaseView];
    }

    shown = nil;
#if TARGET_OS_OSX
    [self watchWindow:nil];
#endif
    [self removeFromSuperview];
    [self fail:@"The output that showed the native view closed, so the view went with its window."];
}

#if TARGET_OS_OSX
- (void)focus:(NativeViewClient::FocusEntry)entry {
    if ([shown respondsToSelector:@selector(focus:)]) {
        [shown focus:entry == NativeViewClient::FocusEntry::Last ? @"last" : @"first"];
        return;
    }

    if (before == nil || self.window == nil) {
        return;
    }

    if (entry == NativeViewClient::FocusEntry::Last) {
        [self.window selectKeyViewPrecedingView:after];
    } else {
        [self.window selectKeyViewFollowingView:before];
    }
}

- (void)blur {
    NSView* content = views.content;
    if (holdsFocus && content != nil) {
        [self.window makeFirstResponder:content];
    }
}

- (void)leaveFocusForward:(BOOL)forward {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        [self report:NativeViewsClient::Event{.kind = forward ? NativeViewsClient::EventKind::FocusNext : NativeViewsClient::EventKind::FocusPrevious}];
    });
    // clang-format on
    NSView* content = views.content;
    if (content != nil && self.window != nil) {
        [self.window makeFirstResponder:content];
    }
}

// The view follows the first responder of its window, so it tells the engine when the focus of the keyboard comes into the view of the plugin or leaves it, such as with a click on one of its fields.
- (void)viewDidMoveToWindow {
    [super viewDidMoveToWindow];
    [self watchWindow:self.window];
}

- (void)watchWindow:(NSWindow*)window {
    if (watched == window) {
        return;
    }

    [watched removeObserver:self forKeyPath:@"firstResponder"];
    watched = window;
    [watched addObserver:self forKeyPath:@"firstResponder" options:0 context:nil];
}

- (void)observeValueForKeyPath:(NSString*)keyPath ofObject:(id)object change:(NSDictionary<NSKeyValueChangeKey, id>*)change context:(void*)context {
    NSResponder* responder = watched.firstResponder;
    const BOOL inside = [responder isKindOfClass:NSView.class] && responder != before && responder != after && [static_cast<NSView*>(responder) isDescendantOf:inner];
    [self noteFocus:inside];
}

- (void)dealloc {
    [watched removeObserver:self forKeyPath:@"firstResponder"];
}

- (NSView*)hitTest:(NSPoint)point {
    if (interaction == NativeViewsClient::Interaction::None) {
        return nil;
    }

    for (const CGRect& region : regions) {
        if (NSPointInRect(point, region)) {
            return nil;
        }
    }

    NSView* hit = [super hitTest:point];
    return hit == self ? nil : hit;
}
#else
- (UIView*)content {
    return views.content;
}

// Only the engine moves the focus of the system into the view, and a move that leaves it from inside tells the engine which way it went instead, so the focus of the GUI moves on.
- (void)focus:(NativeViewClient::FocusEntry)entry {
    focusAsked = YES;
    if ([shown respondsToSelector:@selector(focus:)]) {
        [shown focus:entry == NativeViewClient::FocusEntry::Last ? @"last" : @"first"];
        return;
    }

    UIFocusSystem* system = [UIFocusSystem focusSystemForEnvironment:self];
    [system requestFocusUpdateToEnvironment:self];
    [system updateFocusIfNeeded];
}

// UIKit hands the presses of a keyboard to the first responder alone, so once a field of the plugin ended its editing the view of the app takes that place, as it does after a text field of the GUI, unless another view of the window holds it by now.
- (void)returnKeys {
    [self endEditing:YES];
#if !TARGET_OS_TV
    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    if (![HaylenNativeViewHost holdsFirstResponder:window]) {
        [window.rootViewController.view becomeFirstResponder];
    }
#endif
}

#if !TARGET_OS_TV
+ (BOOL)holdsFirstResponder:(UIView*)view {
    if (view.isFirstResponder) {
        return YES;
    }

    for (UIView* child in view.subviews) {
        if ([HaylenNativeViewHost holdsFirstResponder:child]) {
            return YES;
        }
    }

    return NO;
}
#endif

- (void)blur {
    focusAsked = NO;
    [self returnKeys];
    UIView* content = views.content;
    UIFocusSystem* system = [UIFocusSystem focusSystemForEnvironment:self];
    if (!holdsFocus || content == nil || system == nil) {
        return;
    }

    releasing = YES;
    [system requestFocusUpdateToEnvironment:content];
    [system updateFocusIfNeeded];
    releasing = NO;
}

- (NSArray<id<UIFocusEnvironment>>*)preferredFocusEnvironments {
    UIView* view = focusAsked && [shown respondsToSelector:@selector(view)] ? shown.view : nil;
    return view != nil ? @[ view ] : @[];
}

- (BOOL)shouldUpdateFocusInContext:(UIFocusUpdateContext*)context {
    const BOOL wasInside = [context.previouslyFocusedView isDescendantOfView:inner];
    const BOOL willBeInside = [context.nextFocusedView isDescendantOfView:inner];
    if (!wasInside && willBeInside) {
        return focusAsked;
    }

    if (!wasInside || willBeInside || releasing) {
        return YES;
    }

    const UIFocusHeading heading = context.focusHeading;
    const BOOL forward = (heading & (UIFocusHeadingNext | UIFocusHeadingDown | UIFocusHeadingRight)) != 0;
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        [self report:NativeViewsClient::Event{.kind = forward ? NativeViewsClient::EventKind::FocusNext : NativeViewsClient::EventKind::FocusPrevious}];
    });
    // clang-format on
    return NO;
}

- (void)didUpdateFocusInContext:(UIFocusUpdateContext*)context withAnimationCoordinator:(UIFocusAnimationCoordinator*)coordinator {
    [super didUpdateFocusInContext:context withAnimationCoordinator:coordinator];
    [self noteFocus:[context.nextFocusedView isDescendantOfView:inner]];
}

#if !TARGET_OS_TV
- (void)tapped {
    [self noteFocus:YES];
}

- (BOOL)gestureRecognizer:(UIGestureRecognizer*)gestureRecognizer shouldRecognizeSimultaneouslyWithGestureRecognizer:(UIGestureRecognizer*)otherGestureRecognizer {
    return YES;
}
#endif

- (UIView*)hitTest:(CGPoint)point withEvent:(UIEvent*)event {
    if (interaction == NativeViewsClient::Interaction::None) {
        return nil;
    }

    const CGPoint place = [self convertPoint:point toView:self.superview];
    for (const CGRect& region : regions) {
        if (CGRectContainsPoint(region, place)) {
            return nil;
        }
    }

    UIView* hit = [super hitTest:point withEvent:event];
    return hit == self ? nil : hit;
}
#endif

- (void)noteFocus:(BOOL)inside {
    if (inside == holdsFocus) {
        return;
    }

    holdsFocus = inside;
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        [self report:NativeViewsClient::Event{.kind = inside ? NativeViewsClient::EventKind::Focused : NativeViewsClient::EventKind::Blurred}];
    });
    // clang-format on
}

@end
