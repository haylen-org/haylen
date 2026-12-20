#import "platform/apple/HaylenAccessibilityView.h"

#include <optional>

#include "haylen/math/Rect.hpp"
#include "platform/NativeWindow.hpp"
#import "platform/apple/HaylenAccessibilityElement.h"

using haylen::platform::AccessibilityElements;

@implementation HaylenAccessibilityView {
    std::shared_ptr<const AccessibilityElements> elements;
    NSMutableDictionary<NSNumber*, HaylenAccessibilityElement*>* known;
    NSArray<HaylenAccessibilityElement*>* shown;
    std::uint64_t focusedId;
    BOOL asked;
}

+ (HaylenAccessibilityView*)shared {
    static HaylenAccessibilityView* view = [[HaylenAccessibilityView alloc] initWithFrame:CGRectZero];
    return view;
}

- (instancetype)initWithFrame:(CGRect)frame {
    self = [super initWithFrame:frame];
    known = [NSMutableDictionary dictionary];
    shown = @[];
    self.translatesAutoresizingMaskIntoConstraints = NO;
#if !TARGET_OS_OSX
    self.userInteractionEnabled = NO;
    self.isAccessibilityElement = NO;
#endif
    return self;
}

#if TARGET_OS_OSX
- (void)attachToView:(NSView*)host {
#else
- (void)attachToView:(UIView*)host {
#endif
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

// The view keeps one object for every element id, creates or updates only the elements that the update changed and orders the objects again only when an element came, went or moved, which tells the screen reader that the layout changed, with the element to move to when the focus moved.
- (void)updateElements:(const std::shared_ptr<const AccessibilityElements>&)value changes:(const AccessibilityElements::Changes&)changes {
    elements = value;
    if (changes.replaces) {
        [known removeAllObjects];
    }

    for (const std::uint64_t id : changes.removed) {
        [known removeObjectForKey:@(id)];
    }

    for (const std::uint64_t id : changes.changed) {
        const std::optional<AccessibilityElements::Entry> entry = elements->find(id);
        NSNumber* key = @(id);
        HaylenAccessibilityElement* object = known[key];
        if (object == nil) {
            object = [[HaylenAccessibilityElement alloc] initWithIdentifier:id view:self];
            known[key] = object;
        }

        [object update:entry->element];
    }

    if (changes.structureChanged) {
        NSMutableArray<HaylenAccessibilityElement*>* ordered = [NSMutableArray arrayWithCapacity:known.count];
        [self appendChildrenOf:0 to:ordered];
        shown = ordered;
    }

    const BOOL refocused = changes.focused != focusedId;
    focusedId = changes.focused;
    HaylenAccessibilityElement* target = focusedId != 0 ? known[@(focusedId)] : nil;
#if TARGET_OS_OSX
    if (changes.structureChanged) {
        NSAccessibilityPostNotification(self, NSAccessibilityLayoutChangedNotification);
    }

    if (refocused && target != nil) {
        NSAccessibilityPostNotification(target, NSAccessibilityFocusedUIElementChangedNotification);
    }
#else
    if (changes.structureChanged || (refocused && target != nil)) {
        UIAccessibilityPostNotification(UIAccessibilityLayoutChangedNotification, refocused ? target : nil);
    }
#endif
}

// The objects follow the order that a reader moves through the elements, each element before its children.
- (void)appendChildrenOf:(std::uint64_t)parent to:(NSMutableArray<HaylenAccessibilityElement*>*)ordered {
    for (const std::uint64_t id : elements->getChildren(parent)) {
        [ordered addObject:known[@(id)]];
        [self appendChildrenOf:id to:ordered];
    }
}

- (CGRect)frameOfElement:(std::uint64_t)identifier {
    const std::optional<haylen::math::Rect> bounds = elements->getScreenBounds(identifier);
    if (!bounds) {
        return CGRectZero;
    }

    const CGFloat scale = haylen::platform::NativeWindow::getScale();
    CGRect frame = CGRectMake(bounds->x / scale, bounds->y / scale, bounds->width / scale, bounds->height / scale);
#if TARGET_OS_OSX
    // AppKit places the frames of elements from the bottom of the view.
    frame.origin.y = self.bounds.size.height - CGRectGetMaxY(frame);
#endif
    return frame;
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
- (NSArray*)accessibilityElements {
    asked = YES;
    return shown;
}

- (NSInteger)accessibilityElementCount {
    asked = YES;
    return static_cast<NSInteger>(shown.count);
}

- (id)accessibilityElementAtIndex:(NSInteger)index {
    return shown[static_cast<NSUInteger>(index)];
}

- (NSInteger)indexOfAccessibilityElement:(id)element {
    const NSUInteger index = [shown indexOfObject:element];
    return index == NSNotFound ? NSNotFound : static_cast<NSInteger>(index);
}
#endif

@end
