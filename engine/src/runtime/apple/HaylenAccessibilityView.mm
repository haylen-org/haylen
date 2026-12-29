#import "runtime/apple/HaylenAccessibilityView.h"

#include <algorithm>
#include <optional>
#include <vector>

#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "platform/SystemStateService.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/Process.hpp"
#import "runtime/apple/HaylenAccessibilityElement.h"
#import "runtime/apple/HaylenNativeViewHost.h"
#import "runtime/apple/HaylenNativeViewsLayer.h"
#import "runtime/apple/Strings.hpp"

using haylen::platform::AccessibilityElement;
using haylen::platform::AccessibilityElements;
using haylen::platform::BoundaryGuard;

@implementation HaylenAccessibilityView {
    std::shared_ptr<const AccessibilityElements> elements;
    NSMutableDictionary<NSNumber*, HaylenAccessibilityElement*>* known;
    NSArray* shown;
    __weak HaylenNativeViewsLayer* nativeViews;
    std::uint64_t focusedId;
#if !TARGET_OS_OSX
    // The area that scrolls by the page that the screen reader asked for, or 0.
    std::uint64_t paging;
#endif
    BOOL asked;
}

#if !TARGET_OS_OSX
@synthesize pinned;
#endif

- (instancetype)initWithFrame:(CGRect)frame {
    self = [super initWithFrame:frame];
    known = [NSMutableDictionary dictionary];
    shown = @[];
    self.translatesAutoresizingMaskIntoConstraints = NO;
#if !TARGET_OS_OSX
    self.isAccessibilityElement = NO;
#endif
    return self;
}

#if TARGET_OS_OSX
- (void)attachToView:(NSView*)host nativeViews:(HaylenNativeViewsLayer*)views {
#else
- (void)attachToView:(UIView*)host nativeViews:(HaylenNativeViewsLayer*)views {
#endif
    nativeViews = views;
    [host addSubview:self];
    [NSLayoutConstraint activateConstraints:@[
        [self.leftAnchor constraintEqualToAnchor:host.leftAnchor],
        [self.rightAnchor constraintEqualToAnchor:host.rightAnchor],
        [self.topAnchor constraintEqualToAnchor:host.topAnchor],
        [self.bottomAnchor constraintEqualToAnchor:host.bottomAnchor],
    ]];
}

- (BOOL)wanted {
#if TARGET_OS_OSX
    return asked || NSWorkspace.sharedWorkspace.voiceOverEnabled;
#else
    return asked || UIAccessibilityIsVoiceOverRunning() || UIAccessibilityIsSwitchControlRunning();
#endif
}

// The view keeps one object for every element id, creates or updates only the elements that the update changed and orders the objects again only when an element came, went or moved, or when the view takes its first elements, whose first update may name only some of them. It tells the screen reader that the layout changed when the objects moved or an element moved its frame or the frames of its children, such as an area that scrolled, with the element to move to when the focus moved.
- (void)updateElements:(const std::shared_ptr<const AccessibilityElements>&)value changes:(const AccessibilityElements::Changes&)changes {
    const BOOL fresh = elements != value;
    elements = value;
    if (fresh || changes.replaces) {
        [known removeAllObjects];
    }

    for (const std::uint64_t id : changes.removed) {
        [known removeObjectForKey:@(id)];
    }

    BOOL moved = NO;
    for (const std::uint64_t id : changes.changed) {
        const std::optional<AccessibilityElements::Entry> entry = elements->find(id);
        HaylenAccessibilityElement* object = known[@(id)];
        if (object == nil) {
            object = [self addObjectOf:id];
        }

        moved = [object update:*entry] || moved;
    }

    const BOOL reordered = fresh || changes.structureChanged;
    if (reordered) {
        shown = [self objectsOfChildrenOf:0];
    }

    const BOOL refocused = changes.focused != focusedId;
    focusedId = changes.focused;
    HaylenAccessibilityElement* target = focusedId != 0 ? known[@(focusedId)] : nil;
#if TARGET_OS_OSX
    if (reordered || moved) {
        NSAccessibilityPostNotification(self, NSAccessibilityLayoutChangedNotification);
    }

    if (refocused && target != nil) {
        NSAccessibilityPostNotification(target, NSAccessibilityFocusedUIElementChangedNotification);
    }
#else
    if (reordered || moved || (refocused && target != nil)) {
        UIAccessibilityPostNotification(UIAccessibilityLayoutChangedNotification, refocused ? target : nil);
    }

    // VoiceOver reads the screen again once the page shows and says which items of a list do, as it does for the lists of UIKit, and stays silent until it hears so.
    if (paging != 0 && std::ranges::find(changes.changed, paging) != changes.changed.end()) {
        const std::optional<AccessibilityElements::Entry> area = elements->find(paging);
        NSString* items = area && !area->element.itemsShown.empty() ? haylen::platform::apple::Strings::toNSString(area->element.itemsShown) : nil;
        paging = 0;
        UIAccessibilityPostNotification(UIAccessibilityPageScrolledNotification, items);
    }

    [self pin:target != nil && target.nativeView == 0 ? target : nil];
#endif
}

- (HaylenAccessibilityElement*)addObjectOf:(std::uint64_t)identifier {
    HaylenAccessibilityElement* object = [[HaylenAccessibilityElement alloc] initWithIdentifier:identifier view:self];
    known[@(identifier)] = object;
    return object;
}

#if TARGET_OS_OSX
// The objects of the children of an element, or of the roots for 0, in the order that a reader moves through them, with the host of the native view that an element shows as its last child. Each object holds the objects of its own children and names its parent, or the view for a root, so AppKit reads lists, menus, areas that scroll and dialogs as the containers of their items. An element that no update named since the view took the elements gets its object here.
- (NSArray*)objectsOfChildrenOf:(std::uint64_t)parent {
    id parentObject = parent != 0 ? known[@(parent)] : self;
    const std::vector<std::uint64_t> children = elements->getChildren(parent);
    NSMutableArray* objects = [NSMutableArray arrayWithCapacity:children.size()];
    for (const std::uint64_t id : children) {
        HaylenAccessibilityElement* object = [self knownObjectOf:id];
        object.accessibilityParent = parentObject;
        NSMutableArray* inside = [[self objectsOfChildrenOf:id] mutableCopy];
        HaylenNativeViewHost* host = object.nativeView != 0 ? [nativeViews findHost:object.nativeView] : nil;
        if (host != nil) {
            host.accessibilityParent = object;
            [inside addObject:host];
        }

        object.accessibilityChildren = inside;
        [objects addObject:object];
    }

    return objects;
}
#else
// The objects of the descendants of an element, or of the whole tree for 0, in the order that a reader moves through them, each element before the host of the native view that it shows and before its children, since UIKit reads the elements of one container as a flat list. An element that no update named since the view took the elements gets its object here.
- (NSArray*)objectsOfChildrenOf:(std::uint64_t)parent {
    NSMutableArray* ordered = [NSMutableArray arrayWithCapacity:known.count];
    [self appendChildrenOf:parent to:ordered];
    return ordered;
}

- (void)appendChildrenOf:(std::uint64_t)parent to:(NSMutableArray*)ordered {
    for (const std::uint64_t id : elements->getChildren(parent)) {
        HaylenAccessibilityElement* object = [self knownObjectOf:id];
        [ordered addObject:object];
        HaylenNativeViewHost* host = object.nativeView != 0 ? [nativeViews findHost:object.nativeView] : nil;
        if (host != nil) {
            [ordered addObject:host];
        }

        [self appendChildrenOf:id to:ordered];
    }
}
#endif

- (HaylenAccessibilityElement*)knownObjectOf:(std::uint64_t)identifier {
    HaylenAccessibilityElement* object = known[@(identifier)];
    if (object != nil) {
        return object;
    }

    const std::optional<AccessibilityElements::Entry> entry = elements->find(identifier);
    object = [self addObjectOf:identifier];
    [object update:*entry];
    return object;
}

- (CGRect)frameOfElement:(std::uint64_t)identifier {
    const std::optional<haylen::math::Rect2D> bounds = elements->getScreenBounds(identifier);
    if (!bounds) {
        return CGRectZero;
    }

    const CGFloat scale = [self scale];
    CGRect frame = CGRectMake(bounds->x / scale, bounds->y / scale, bounds->width / scale, bounds->height / scale);
#if TARGET_OS_OSX
    // AppKit places the frames of elements from the bottom of the view.
    frame.origin.y = self.bounds.size.height - CGRectGetMaxY(frame);
#endif
    return frame;
}

// The object of the element on top at a point of the view, as the elements draw over each other, or the host of the native view that it shows. The search of the system would take the first element in the order of the reader, such as a native view under a button that a GUI draws over it.
- (id)objectAtPoint:(CGPoint)point {
    // clang-format off
    return BoundaryGuard::run(__func__, nil, [&]() -> id {
        if (elements == nullptr) {
            return nil;
        }

        const CGFloat scale = [self scale];
        const std::uint64_t found = elements->findAt({static_cast<float>(point.x * scale), static_cast<float>(point.y * scale)});
        if (found == 0) {
            return nil;
        }

        HaylenAccessibilityElement* object = [self knownObjectOf:found];
        HaylenNativeViewHost* host = object.nativeView != 0 ? [nativeViews findHost:object.nativeView] : nil;
        return host != nil ? static_cast<id>(host) : object;
    });
    // clang-format on
}

// The pixels of the framebuffer in each point of the view.
- (CGFloat)scale {
    return self.output ? [self pixelsPerPoint] : haylen::platform::NativeWindow::getScale();
}

// The target of an output takes every pixel of its window.
- (CGFloat)pixelsPerPoint {
#if TARGET_OS_OSX
    return self.window != nil ? self.window.backingScaleFactor : 1.0;
#else
    return self.window != nil ? self.traitCollection.displayScale : 1.0;
#endif
}

- (void)announce:(NSString*)text interrupt:(BOOL)interrupt {
#if TARGET_OS_OSX
    id element = self.window != nil ? static_cast<id>(self.window) : static_cast<id>(NSApp);
    NSAccessibilityPostNotificationWithUserInfo(element, NSAccessibilityAnnouncementRequestedNotification, @{NSAccessibilityAnnouncementKey : text, NSAccessibilityPriorityKey : @(interrupt ? NSAccessibilityPriorityHigh : NSAccessibilityPriorityMedium)});
#else
#if TARGET_OS_VISION
    NSDictionary* attributes = @{UIAccessibilitySpeechAttributeAnnouncementPriority : interrupt ? UIAccessibilityPriorityHigh : UIAccessibilityPriorityDefault};
#else
    NSDictionary* attributes = @{UIAccessibilitySpeechAttributeQueueAnnouncement : @(!interrupt)};
#endif
    NSAttributedString* announcement = [[NSAttributedString alloc] initWithString:text attributes:attributes];
    UIAccessibilityPostNotification(UIAccessibilityAnnouncementNotification, announcement);
#endif
}

#if TARGET_OS_OSX
// The view lets every click through to the app and stands for the UI as a group whose children are its elements.
- (NSView*)hitTest:(NSPoint)point {
    return nil;
}

// AppKit hands the point on the screen, which counts from the bottom, while the elements count from the top.
- (id)accessibilityHitTest:(NSPoint)point {
    asked = YES;
    const NSPoint place = [self convertPoint:[self.window convertPointFromScreen:point] fromView:nil];
    id object = [self objectAtPoint:CGPointMake(place.x, self.bounds.size.height - place.y)];
    if ([object isKindOfClass:HaylenNativeViewHost.class]) {
        return [object accessibilityHitTest:point];
    }

    return object != nil ? object : self;
}

- (BOOL)isAccessibilityElement {
    return YES;
}

- (NSAccessibilityRole)accessibilityRole {
    return NSAccessibilityGroupRole;
}

- (NSArray*)accessibilityChildren {
    asked = YES;
    return shown;
}
#else
// The view lets every touch through to the app. It takes part in the focus system all the same, which leaves out the views that take no touches.
- (UIView*)hitTest:(CGPoint)point withEvent:(UIEvent*)event {
    return nil;
}

// The focus of UIKit moves to the element that holds the focus of the GUI. UIKit takes a request only from an environment around the item that holds its focus, so the root of the window asks, which lies around every item and whose preferred focus is the element. The focus leaves the elements once the focus of the GUI is on none of them, unless it already moved on, such as into the host of a native view. A focus system that defers the focus until the person uses a keyboard shows it once the person does.
- (void)pin:(HaylenAccessibilityElement*)element {
    if (element == pinned) {
        return;
    }

    pinned = element;
    UIFocusSystem* system = [UIFocusSystem focusSystemForEnvironment:self];
    if (system == nil) {
        return;
    }

    if (element != nil) {
        [system requestFocusUpdateToEnvironment:self.window.rootViewController];
    } else if ([self holds:system.focusedItem]) {
        [system requestFocusUpdateToEnvironment:self];
    }

    [system updateFocusIfNeeded];
}

// UIKit keeps the focused item inside the first responder: as the focus moves to an item, it goes up the responder chain from there to the first responder that can take the keyboard, and without one it takes the keyboard from the field that edits. The hidden field of the GUI lies beside this view, so the chain of the elements leads through it while it edits and its edit goes on.
- (UIResponder*)nextResponder {
    for (UIView* view in self.superview.subviews) {
        if (view.isFirstResponder && [view conformsToProtocol:@protocol(UITextInput)]) {
            return view;
        }
    }

    return [super nextResponder];
}

- (NSArray<id<UIFocusEnvironment>>*)preferredFocusEnvironments {
    return pinned != nil ? @[ pinned ] : @[];
}

// UIView lists its subviews that intersect the rect, and the element that holds the focus of the GUI is the one focus item of the view besides them.
- (NSArray<id<UIFocusItem>>*)focusItemsInRect:(CGRect)rect {
    NSArray<id<UIFocusItem>>* items = [super focusItemsInRect:rect];
    HaylenAccessibilityElement* element = pinned;
    if (element == nil || !CGRectIntersectsRect(rect, element.frame)) {
        return items;
    }

    return [items arrayByAddingObject:element];
}

// The engine moves the focus of the GUI with the keys, the remote and the gamepads that reach it as plain input, so the focus system keeps the focus of UIKit on the element that holds it: it never moves the focus away from it by a heading of the person, and no update lands on another element of the view. An update without a heading, such as the one that the host of a native view asks for once the focus of the GUI reaches it, leaves the element.
- (BOOL)shouldUpdateFocusInContext:(UIFocusUpdateContext*)context {
    id<UIFocusItem> next = context.nextFocusedItem;
    if ([self holds:next]) {
        return next == pinned;
    }

    if ([self holds:context.previouslyFocusedItem] && context.focusHeading != UIFocusHeadingNone) {
        return NO;
    }

    return [super shouldUpdateFocusInContext:context];
}

- (BOOL)holds:(id<UIFocusItem>)item {
    if (![item isKindOfClass:HaylenAccessibilityElement.class]) {
        return NO;
    }

    HaylenAccessibilityElement* element = static_cast<HaylenAccessibilityElement*>(item);
    return known[@(element.identifier)] == element;
}

- (NSArray*)accessibilityElements {
    asked = YES;
    return shown;
}

- (BOOL)scrollElement:(std::uint64_t)identifier direction:(UIAccessibilityScrollDirection)direction {
    if (elements == nullptr) {
        return NO;
    }

    // The content of an area starts at the side where the language starts, so a page to the right goes on in a language that reads from left to right and back in one that reads from right to left.
    const bool rightToLeft = self.effectiveUserInterfaceLayoutDirection == UIUserInterfaceLayoutDirectionRightToLeft;
    std::optional<bool> sideways;
    bool forward = false;
    switch (direction) {
    case UIAccessibilityScrollDirectionRight:
        sideways = true;
        forward = !rightToLeft;
        break;
    case UIAccessibilityScrollDirectionLeft:
        sideways = true;
        forward = rightToLeft;
        break;
    case UIAccessibilityScrollDirectionDown:
        sideways = false;
        forward = true;
        break;
    case UIAccessibilityScrollDirectionUp:
        sideways = false;
        break;
    case UIAccessibilityScrollDirectionNext:
        forward = true;
        break;
    case UIAccessibilityScrollDirectionPrevious:
        break;
    }

    const AccessibilityElement::Action page = forward ? AccessibilityElement::ScrollForward : AccessibilityElement::ScrollBackward;
    paging = elements->findScrolling(identifier, page, sideways);
    if (paging == 0) {
        return NO;
    }

    haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = paging, .action = page});
    return YES;
}

// The element that a finger finds as it explores the screen, which UIKit asks for from iOS, iPadOS, Mac Catalyst and tvOS 18 and visionOS 2 on.
- (id)accessibilityHitTest:(CGPoint)point withEvent:(UIEvent*)event API_AVAILABLE(ios(18.0), tvos(18.0), visionos(2.0)) {
    asked = YES;
    id object = [self objectAtPoint:point];
    if ([object isKindOfClass:HaylenNativeViewHost.class]) {
        return [object accessibilityHitTest:[self convertPoint:point toView:object] withEvent:event];
    }

    return [object isAccessibilityElement] ? object : nil;
}

- (NSInteger)accessibilityElementCount {
    asked = YES;
    return static_cast<NSInteger>(shown.count);
}

- (id)accessibilityElementAtIndex:(NSInteger)index {
    if (index < 0 || static_cast<NSUInteger>(index) >= shown.count) {
        return nil;
    }

    return shown[static_cast<NSUInteger>(index)];
}

- (NSInteger)indexOfAccessibilityElement:(id)element {
    const NSUInteger index = [shown indexOfObject:element];
    return index == NSNotFound ? NSNotFound : static_cast<NSInteger>(index);
}
#endif

@end
