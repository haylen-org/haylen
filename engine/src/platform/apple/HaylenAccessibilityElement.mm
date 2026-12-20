#import "platform/apple/HaylenAccessibilityElement.h"

#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "platform/AccessibilityRelay.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/SystemStateService.hpp"
#import "platform/apple/AppleStrings.hpp"
#import "platform/apple/HaylenAccessibilityView.h"

using haylen::platform::AccessibilityElement;
using haylen::platform::AccessibilityElements;
using haylen::platform::AccessibilityRelay;
using haylen::platform::AppleStrings;
using haylen::platform::BoundaryGuard;

@implementation HaylenAccessibilityElement {
    __weak HaylenAccessibilityView* view;
    std::uint8_t actions;
    haylen::math::Rect bounds;
    haylen::math::Vec2 offset;
    bool clipsChildren;
    bool placed;
}

#if TARGET_OS_OSX
- (instancetype)initWithIdentifier:(std::uint64_t)identifier view:(HaylenAccessibilityView*)parent {
    self = [super init];
    _identifier = identifier;
    view = parent;
    self.accessibilityParent = parent;
    return self;
}
#else
- (instancetype)initWithIdentifier:(std::uint64_t)identifier view:(HaylenAccessibilityView*)container {
    self = [super initWithAccessibilityContainer:container];
    _identifier = identifier;
    view = container;
    return self;
}
#endif

- (BOOL)update:(const AccessibilityElements::Entry&)entry {
    actions = entry.element.actions;
    [self describe:entry.element];

    const bool moved = !placed || entry.element.bounds != bounds || entry.offset != offset || entry.clipsChildren != clipsChildren;
    placed = true;
    bounds = entry.element.bounds;
    offset = entry.offset;
    clipsChildren = entry.clipsChildren;
    return moved;
}

- (void)perform:(AccessibilityElement::Action)action {
    BoundaryGuard::run(__func__, [&] { haylen::platform::SystemStateService::reportAccessibilityAction({.element = _identifier, .action = action}); });
}

#if TARGET_OS_OSX
// The roles of AppKit for the roles of the engine, where switches and tabs are check boxes and radio buttons of their own subrole.
- (void)describe:(const AccessibilityElement&)element {
    using Role = AccessibilityElement::Role;
    NSAccessibilityRole role = NSAccessibilityGroupRole;
    NSAccessibilitySubrole subrole = nil;
    switch (element.role) {
    case Role::Group:
    case Role::PlayArea:
        break;
    case Role::Text:
    case Role::Heading:
    case Role::Alert:
        role = NSAccessibilityStaticTextRole;
        break;
    case Role::Image:
        role = NSAccessibilityImageRole;
        break;
    case Role::Button:
        role = NSAccessibilityButtonRole;
        break;
    case Role::CheckBox:
        role = NSAccessibilityCheckBoxRole;
        break;
    case Role::Switch:
        role = NSAccessibilityCheckBoxRole;
        subrole = NSAccessibilitySwitchSubrole;
        break;
    case Role::RadioGroup:
        role = NSAccessibilityRadioGroupRole;
        break;
    case Role::RadioButton:
        role = NSAccessibilityRadioButtonRole;
        break;
    case Role::TabList:
        role = NSAccessibilityTabGroupRole;
        break;
    case Role::Tab:
        role = NSAccessibilityRadioButtonRole;
        subrole = NSAccessibilityTabButtonSubrole;
        break;
    case Role::Slider:
        role = NSAccessibilitySliderRole;
        break;
    case Role::TextField:
        role = NSAccessibilityTextFieldRole;
        break;
    case Role::ComboBox:
        role = NSAccessibilityPopUpButtonRole;
        break;
    case Role::ProgressBar:
        role = NSAccessibilityProgressIndicatorRole;
        break;
    case Role::List:
        role = NSAccessibilityListRole;
        break;
    case Role::Menu:
        role = NSAccessibilityMenuRole;
        break;
    case Role::MenuItem:
        role = NSAccessibilityMenuItemRole;
        break;
    case Role::ScrollArea:
        role = NSAccessibilityScrollAreaRole;
        break;
    case Role::Link:
        role = NSAccessibilityLinkRole;
        break;
    case Role::Dialog:
        subrole = NSAccessibilityDialogSubrole;
        break;
    }

    self.accessibilityRole = role;
    self.accessibilitySubrole = subrole;
    self.accessibilityLabel = AppleStrings::toNSString(element.label);
    self.accessibilityHelp = element.hint.empty() ? nil : AppleStrings::toNSString(element.hint);
    const bool checkable = element.role == Role::CheckBox || element.role == Role::Switch || element.role == Role::RadioButton || element.role == Role::Tab;
    if (checkable) {
        self.accessibilityValue = @(element.has(AccessibilityElement::Checked) || element.has(AccessibilityElement::Selected) ? 1 : 0);
    } else {
        self.accessibilityValue = element.value.empty() ? nil : AppleStrings::toNSString(element.value);
    }

    self.accessibilityEnabled = !element.has(AccessibilityElement::Disabled);
    self.accessibilitySelected = element.has(AccessibilityElement::Selected);
    self.accessibilityExpanded = element.has(AccessibilityElement::Expanded);
}

// The frame on the screen of the part of the element that shows.
- (NSRect)accessibilityFrame {
    HaylenAccessibilityView* parent = view;
    if (parent == nil) {
        return NSZeroRect;
    }

    const NSRect frame = BoundaryGuard::run(__func__, NSZeroRect, [&] { return [parent frameOfElement:_identifier]; });
    return NSAccessibilityFrameInView(parent, frame);
}

- (BOOL)accessibilityPerformPress {
    if ((actions & AccessibilityElement::Activate) == 0) {
        return NO;
    }

    [self perform:AccessibilityElement::Activate];
    return YES;
}

- (BOOL)accessibilityPerformIncrement {
    if ((actions & AccessibilityElement::Increment) == 0) {
        return NO;
    }

    [self perform:AccessibilityElement::Increment];
    return YES;
}

- (BOOL)accessibilityPerformDecrement {
    if ((actions & AccessibilityElement::Decrement) == 0) {
        return NO;
    }

    [self perform:AccessibilityElement::Decrement];
    return YES;
}

// VoiceOver focuses an element as it moves to it, which moves the focus of the UI there.
- (void)setAccessibilityFocused:(BOOL)focused {
    [super setAccessibilityFocused:focused];

    if (focused && (actions & AccessibilityElement::Focus) != 0) {
        [self perform:AccessibilityElement::Focus];
    }
}
#else
// The traits of UIKit for the roles and states of the engine. Switches and check boxes are toggle buttons where the system has the trait, and selected buttons before, a text field, for which UIKit has no trait, says its label and its text, and menus and areas that scroll, which UIKit has no trait of either, read as the groups of their items.
- (void)describe:(const AccessibilityElement&)element {
    using Role = AccessibilityElement::Role;
    UIAccessibilityTraits traits = UIAccessibilityTraitNone;
    switch (element.role) {
    case Role::Group:
    case Role::RadioGroup:
    case Role::TabList:
    case Role::List:
    case Role::Menu:
    case Role::ScrollArea:
    case Role::Dialog:
    case Role::TextField:
        break;
    case Role::Link:
        traits |= UIAccessibilityTraitLink;
        break;
    case Role::Text:
    case Role::Alert:
        traits |= UIAccessibilityTraitStaticText;
        break;
    case Role::Heading:
        traits |= UIAccessibilityTraitHeader;
        break;
    case Role::Image:
        traits |= UIAccessibilityTraitImage;
        break;
    case Role::Button:
    case Role::RadioButton:
    case Role::ComboBox:
    case Role::MenuItem:
        traits |= UIAccessibilityTraitButton;
        break;
    case Role::Tab:
        traits |= UIAccessibilityTraitTabBar;
        break;
    case Role::CheckBox:
    case Role::Switch:
        traits |= UIAccessibilityTraitButton;
        if (@available(iOS 17, tvOS 17, *)) {
            traits |= UIAccessibilityTraitToggleButton;
        }

        break;
    case Role::Slider:
        traits |= UIAccessibilityTraitAdjustable;
        break;
    case Role::ProgressBar:
        traits |= UIAccessibilityTraitUpdatesFrequently;
        break;
    case Role::PlayArea:
        traits |= UIAccessibilityTraitAllowsDirectInteraction;
        break;
    }

    if (element.has(AccessibilityElement::Checked) || element.has(AccessibilityElement::Selected)) {
        traits |= UIAccessibilityTraitSelected;
    }

    if (element.has(AccessibilityElement::Disabled)) {
        traits |= UIAccessibilityTraitNotEnabled;
    }

    if ((element.actions & (AccessibilityElement::Increment | AccessibilityElement::Decrement)) != 0) {
        traits |= UIAccessibilityTraitAdjustable;
    }

    // A container without a label is no element of its own on UIKit, so VoiceOver moves straight to its items, which follow it in the elements of the view.
    const bool container = element.role == Role::Group || element.role == Role::List || element.role == Role::Menu || element.role == Role::ScrollArea || element.role == Role::RadioGroup || element.role == Role::TabList || element.role == Role::Dialog;
    self.isAccessibilityElement = !container || !element.label.empty();
    self.accessibilityTraits = traits;
    self.accessibilityLabel = AppleStrings::toNSString(element.label);
    self.accessibilityValue = element.value.empty() ? nil : AppleStrings::toNSString(element.value);
    self.accessibilityHint = element.hint.empty() ? nil : AppleStrings::toNSString(element.hint);
}

// The frame on the screen of the part of the element that shows.
- (CGRect)accessibilityFrame {
    HaylenAccessibilityView* container = view;
    if (container == nil) {
        return CGRectZero;
    }

    const CGRect frame = BoundaryGuard::run(__func__, CGRectZero, [&] { return [container frameOfElement:_identifier]; });
    return UIAccessibilityConvertFrameToScreenCoordinates(frame, container);
}

- (BOOL)accessibilityActivate {
    if ((actions & AccessibilityElement::Activate) == 0) {
        return NO;
    }

    [self perform:AccessibilityElement::Activate];
    return YES;
}

- (void)accessibilityIncrement {
    [self perform:AccessibilityElement::Increment];
}

- (void)accessibilityDecrement {
    [self perform:AccessibilityElement::Decrement];
}

// VoiceOver focuses an element as it moves to it, which moves the focus of the UI there.
- (void)accessibilityElementDidBecomeFocused {
    if ((actions & AccessibilityElement::Focus) != 0) {
        [self perform:AccessibilityElement::Focus];
    }
}
#endif

@end
