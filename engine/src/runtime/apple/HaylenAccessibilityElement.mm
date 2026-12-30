#import "runtime/apple/HaylenAccessibilityElement.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <string>
#include <vector>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "platform/AccessibilityRelay.hpp"
#include "platform/AccessibilityText.hpp"
#include "platform/SystemStateService.hpp"
#include "runtime/Process.hpp"
#import "runtime/apple/HaylenAccessibilityScrollBar.h"
#import "runtime/apple/HaylenAccessibilityView.h"
#import "runtime/apple/Strings.hpp"

using haylen::platform::AccessibilityElement;
using haylen::platform::AccessibilityElements;
using haylen::platform::AccessibilityRelay;
using haylen::platform::AccessibilityText;
using haylen::platform::BoundaryGuard;

@implementation HaylenAccessibilityElement {
    __weak HaylenAccessibilityView* view;
    std::uint16_t actions;
    haylen::math::Rect2D bounds;
    haylen::math::Vec2 offset;
    bool clipsChildren;
    bool placed;
    AccessibilityElement::TextRuns text;
    std::vector<std::uint32_t> units;
    std::uint32_t length;
    std::string textValue;
#if TARGET_OS_OSX
    HaylenAccessibilityScrollBar* bar;
#endif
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
#if TARGET_OS_OSX
    [self tellTextChangesOf:entry.element];
#endif
    text = entry.element.text;
    units = AccessibilityText::getStarts(entry.element, AccessibilityText::Unit::Utf16);
    length = AccessibilityText::getLength(entry.element, AccessibilityText::Unit::Utf16);
    [self describe:entry.element];

    textValue = entry.element.value;
    _nativeView = entry.element.nativeView;
    const bool moved = !placed || entry.element.bounds != bounds || entry.offset != offset || entry.clipsChildren != clipsChildren;
    placed = true;
    bounds = entry.element.bounds;
    offset = entry.offset;
    clipsChildren = entry.clipsChildren;
    return moved;
}

- (void)perform:(AccessibilityElement::Action)action {
    BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = _identifier, .action = action}); });
}

- (void)performText:(AccessibilityElement::Action)action start:(std::uint32_t)start end:(std::uint32_t)end text:(NSString*)given {
    BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = _identifier, .action = action, .selectionStart = start, .selectionEnd = end, .text = haylen::platform::apple::Strings::toUtf8(given)}); });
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
    self.accessibilityRoleDescription = element.roleDescription.empty() ? nil : haylen::platform::apple::Strings::toNSString(element.roleDescription);
    self.accessibilityLabel = haylen::platform::apple::Strings::toNSString(element.label);
    self.accessibilityHelp = element.hint.empty() ? nil : haylen::platform::apple::Strings::toNSString(element.hint);
    const bool checkable = element.role == Role::CheckBox || element.role == Role::Switch || element.role == Role::RadioButton || element.role == Role::Tab;
    // The value goes to the element itself, since a screen reader that sets the value replaces the text of the element.
    if (checkable) {
        [super setAccessibilityValue:@(element.has(AccessibilityElement::Checked) || element.has(AccessibilityElement::Selected) ? 1 : 0)];
    } else {
        [super setAccessibilityValue:element.value.empty() ? nil : haylen::platform::apple::Strings::toNSString(element.value)];
    }

    self.accessibilityEnabled = !element.has(AccessibilityElement::Disabled);
    self.accessibilitySelected = element.has(AccessibilityElement::Selected);
    self.accessibilityExpanded = element.has(AccessibilityElement::Expanded);
    // The element that holds the focus of the UI reads as focused, as a control of AppKit with the keyboard focus does, so screen readers and UI tests see where the focus is. The setter of the element moves the focus of the UI, which the element already holds.
    [super setAccessibilityFocused:element.has(AccessibilityElement::Focused)];
    [self describeScrollOf:element];
}

// An area whose content scrolls hands VoiceOver the bar of its axis, as the scroll views of AppKit do, also while the app shows none.
- (void)describeScrollOf:(const AccessibilityElement&)element {
    const bool sideways = element.has(AccessibilityElement::Sideways);
    if (element.scrollShown == 0.0F) {
        bar = nil;
    } else if (bar == nil) {
        bar = [[HaylenAccessibilityScrollBar alloc] initWithArea:self];
    }

    [bar updateFrom:element];
    self.accessibilityVerticalScrollBar = sideways ? nil : bar;
    self.accessibilityHorizontalScrollBar = sideways ? bar : nil;
}

- (BOOL)scrollPage:(BOOL)forward {
    const AccessibilityElement::Action page = forward ? AccessibilityElement::ScrollForward : AccessibilityElement::ScrollBackward;
    if ((actions & page) == 0) {
        return NO;
    }

    [self perform:page];
    return YES;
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

// The command of VoiceOver that shows the menu of an element is the long press of the desktop.
- (BOOL)accessibilityPerformShowMenu {
    if ((actions & AccessibilityElement::LongPress) == 0) {
        return NO;
    }

    [self perform:AccessibilityElement::LongPress];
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

// A screen reader that reads a text hears when its value or its selection changes, as it does from a text field of AppKit.
- (void)tellTextChangesOf:(const AccessibilityElement&)element {
    if (!placed || element.text.graphemes.empty()) {
        return;
    }

    if (element.value != textValue) {
        NSAccessibilityPostNotification(self, NSAccessibilityValueChangedNotification);
    }

    if (element.text.selectionStart != text.selectionStart || element.text.selectionEnd != text.selectionEnd) {
        NSAccessibilityPostNotification(self, NSAccessibilitySelectedTextChangedNotification);
    }
}

// The selectors of text belong to the elements with characters, setting the value or the selection to the elements that take a new text or a selection, and moving to an element to those that take the focus or come into view.
- (BOOL)isAccessibilitySelectorAllowed:(SEL)selector {
    const bool hasCharacters = !text.graphemes.empty();
    if (selector == @selector(setAccessibilityValue:)) {
        return hasCharacters && (actions & AccessibilityElement::ReplaceText) != 0;
    }

    if (selector == @selector(setAccessibilityFocused:)) {
        return (actions & (AccessibilityElement::Focus | AccessibilityElement::ScrollIntoView)) != 0;
    }

    if (selector == @selector(accessibilityPerformShowMenu)) {
        return (actions & AccessibilityElement::LongPress) != 0;
    }

    if (selector == @selector(setAccessibilitySelectedTextRange:)) {
        return hasCharacters && (actions & AccessibilityElement::SetSelection) != 0;
    }

    const bool textual = selector == @selector(accessibilityNumberOfCharacters) || selector == @selector(accessibilitySelectedTextRange) || selector == @selector(accessibilitySelectedText) || selector == @selector(accessibilityVisibleCharacterRange) || selector == @selector(accessibilityInsertionPointLineNumber) || selector == @selector(accessibilityLineForIndex:) || selector == @selector(accessibilityRangeForLine:) || selector == @selector(accessibilityStringForRange:) || selector == @selector(accessibilityRangeForIndex:) || selector == @selector(accessibilityFrameForRange:);
    if (textual) {
        return hasCharacters;
    }

    return [super isAccessibilitySelectorAllowed:selector];
}

// The places in the text of AppKit count UTF-16 units of the value, and the engine counts characters.
- (NSUInteger)unitsOf:(std::uint32_t)character {
    return character < units.size() ? units[character] : length;
}

- (std::uint32_t)characterAt:(NSUInteger)place {
    return AccessibilityText::findCharacter(units, static_cast<std::uint32_t>(std::min<NSUInteger>(place, length)), length);
}

- (NSRange)rangeOfCharacters:(std::uint32_t)start end:(std::uint32_t)end {
    const NSUInteger first = [self unitsOf:start];
    return NSMakeRange(first, [self unitsOf:end] - first);
}

- (NSInteger)accessibilityNumberOfCharacters {
    return length;
}

- (NSRange)accessibilitySelectedTextRange {
    return [self rangeOfCharacters:text.selectionStart end:text.selectionEnd];
}

- (void)setAccessibilitySelectedTextRange:(NSRange)range {
    [self performText:AccessibilityElement::SetSelection start:[self characterAt:range.location] end:[self characterAt:NSMaxRange(range)] text:@""];
}

- (NSString*)accessibilitySelectedText {
    return [self accessibilityStringForRange:self.accessibilitySelectedTextRange];
}

- (NSRange)accessibilityVisibleCharacterRange {
    return NSMakeRange(0, length);
}

- (NSInteger)accessibilityInsertionPointLineNumber {
    return [self lineOf:text.selectionEnd];
}

- (NSInteger)lineOf:(std::uint32_t)character {
    const auto after = std::ranges::upper_bound(text.lineStarts, character);
    return std::max<NSInteger>(std::distance(text.lineStarts.begin(), after) - 1, 0);
}

- (NSInteger)accessibilityLineForIndex:(NSInteger)index {
    return [self lineOf:[self characterAt:static_cast<NSUInteger>(std::max<NSInteger>(index, 0))]];
}

// A text without lines is one line.
- (NSRange)accessibilityRangeForLine:(NSInteger)line {
    const std::size_t count = text.lineStarts.size();
    if (line < 0 || static_cast<std::size_t>(line) >= std::max<std::size_t>(count, 1)) {
        return NSMakeRange(NSNotFound, 0);
    }

    const std::uint32_t start = count == 0 ? 0 : text.lineStarts[static_cast<std::size_t>(line)];
    const std::size_t next = static_cast<std::size_t>(line) + 1;
    const std::uint32_t end = next < count ? text.lineStarts[next] : static_cast<std::uint32_t>(text.graphemes.size());
    return [self rangeOfCharacters:start end:end];
}

- (NSString*)accessibilityStringForRange:(NSRange)range {
    NSString* string = super.accessibilityValue;
    if (![string isKindOfClass:[NSString class]] || NSMaxRange(range) > string.length) {
        return nil;
    }

    return [string substringWithRange:range];
}

// The character that holds a place, which is a letter with its marks, so VoiceOver moves through characters as the person sees them.
- (NSRange)accessibilityRangeForIndex:(NSInteger)index {
    const std::uint32_t character = [self characterAt:static_cast<NSUInteger>(std::max<NSInteger>(index, 0))];
    if (character >= text.graphemes.size()) {
        return NSMakeRange(NSNotFound, 0);
    }

    return [self rangeOfCharacters:character end:character + 1];
}

// The engine knows where the element lies and not where each of its characters lies, so every range of its text lies in the frame of the element.
- (NSRect)accessibilityFrameForRange:(NSRange)range {
    return self.accessibilityFrame;
}

- (void)setAccessibilityValue:(id)value {
    if (![value isKindOfClass:[NSString class]]) {
        return;
    }

    [self performText:AccessibilityElement::ReplaceText start:0 end:static_cast<std::uint32_t>(text.graphemes.size()) text:value];
}

// VoiceOver focuses an element as it moves to it, which moves the focus of the UI there. An element that takes no focus, such as a text, comes into view instead, so the elements after it are there for the next move, and it never reads as focused.
- (void)setAccessibilityFocused:(BOOL)focused {
    if ((actions & AccessibilityElement::Focus) != 0) {
        [super setAccessibilityFocused:focused];
        if (focused) {
            [self perform:AccessibilityElement::Focus];
        }
    } else if (focused && (actions & AccessibilityElement::ScrollIntoView) != 0) {
        [self perform:AccessibilityElement::ScrollIntoView];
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
    self.accessibilityLabel = haylen::platform::apple::Strings::toNSString(element.label);
    self.accessibilityValue = element.value.empty() ? nil : haylen::platform::apple::Strings::toNSString(element.value);
    self.accessibilityHint = element.hint.empty() ? nil : haylen::platform::apple::Strings::toNSString(element.hint);
    [self offerLongPressOf:element];
}

// VoiceOver keeps the touch that rests for itself, so the long press is an action that it lists for the element.
- (void)offerLongPressOf:(const AccessibilityElement&)element {
    const bool offers = (element.actions & AccessibilityElement::LongPress) != 0;
    NSString* name = offers ? haylen::platform::apple::Strings::toNSString(element.longPressName) : nil;
    if (name == nil) {
        self.accessibilityCustomActions = nil;
        return;
    }

    if (![self.accessibilityCustomActions.firstObject.name isEqualToString:name]) {
        self.accessibilityCustomActions = @[ [[UIAccessibilityCustomAction alloc] initWithName:name target:self selector:@selector(performLongPress)] ];
    }
}

- (BOOL)performLongPress {
    [self perform:AccessibilityElement::LongPress];
    return YES;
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

// VoiceOver focuses an element as it moves to it, which moves the focus of the UI there. An element that takes no focus, such as a text, comes into view instead, so the elements after it are there for the next move.
- (void)accessibilityElementDidBecomeFocused {
    if ((actions & AccessibilityElement::Focus) != 0) {
        [self perform:AccessibilityElement::Focus];
    } else if ((actions & AccessibilityElement::ScrollIntoView) != 0) {
        [self perform:AccessibilityElement::ScrollIntoView];
    }
}

// VoiceOver asks the element that it reads to scroll when three fingers swipe, and the area around it answers.
- (BOOL)accessibilityScroll:(UIAccessibilityScrollDirection)direction {
    HaylenAccessibilityView* container = view;
    return container != nil && BoundaryGuard::run(__func__, NO, [&]() -> BOOL { return [container scrollElement:_identifier direction:direction]; });
}

// Only the element that holds the focus of the GUI takes the focus of UIKit, which its view moves there, so the focus system, XCUITest and the search of the Apple TV read where the focus of the GUI is.
- (BOOL)canBecomeFocused {
    HaylenAccessibilityView* container = view;
    return container != nil && container.pinned == self;
}

// The frame in the coordinate space of the view, which is the container of the focus items of the view.
- (CGRect)frame {
    HaylenAccessibilityView* container = view;
    if (container == nil) {
        return CGRectZero;
    }

    return BoundaryGuard::run(__func__, CGRectZero, [&] { return [container frameOfElement:_identifier]; });
}

- (id<UIFocusEnvironment>)parentFocusEnvironment {
    return view;
}

- (id<UIFocusItemContainer>)focusItemContainer {
    return nil;
}

- (NSArray<id<UIFocusEnvironment>>*)preferredFocusEnvironments {
    return @[];
}

- (void)setNeedsFocusUpdate {
    [[UIFocusSystem focusSystemForEnvironment:self] requestFocusUpdateToEnvironment:self];
}

- (void)updateFocusIfNeeded {
    [[UIFocusSystem focusSystemForEnvironment:self] updateFocusIfNeeded];
}

- (BOOL)shouldUpdateFocusInContext:(UIFocusUpdateContext*)context {
    return YES;
}

- (void)didUpdateFocusInContext:(UIFocusUpdateContext*)context withAnimationCoordinator:(UIFocusAnimationCoordinator*)coordinator {
}

#if !TARGET_OS_TV
// The GUI draws the focus of its controls itself, so the system draws no halo around the element.
- (UIFocusEffect*)focusEffect {
    return nil;
}
#endif

// A focus system that defers the focus until the person uses a keyboard still shows the focus of the GUI, which the app already shows.
- (UIFocusItemDeferralMode)focusItemDeferralMode API_AVAILABLE(ios(18.0), tvos(18.0)) {
    return UIFocusItemDeferralModeNever;
}
#endif

@end
