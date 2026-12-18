#import "platform/apple/AppleAccessibility.hpp"

#if TARGET_OS_OSX
#import <AppKit/AppKit.h>
#else
#import <UIKit/UIKit.h>
#endif

#include <cstddef>

#include "platform/BoundaryGuard.hpp"
#include "platform/Process.hpp"

namespace haylen::platform {

void AppleAccessibility::observe() {
#if TARGET_OS_OSX
    [NSWorkspace.sharedWorkspace.notificationCenter addObserverForName:NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification object:nil queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification* notification) { BoundaryGuard::run(notification.name.UTF8String, [] { report(); }); }];
#else
    for (NSNotificationName name in @[ UIAccessibilityReduceMotionStatusDidChangeNotification, UIAccessibilityDarkerSystemColorsStatusDidChangeNotification, UIAccessibilityReduceTransparencyStatusDidChangeNotification, UIAccessibilityVoiceOverStatusDidChangeNotification, UIContentSizeCategoryDidChangeNotification ]) {
        [NSNotificationCenter.defaultCenter addObserverForName:name object:nil queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification* notification) { BoundaryGuard::run(notification.name.UTF8String, [] { report(); }); }];
    }
#endif
    report();
}

void AppleAccessibility::report() {
    Process::getCurrent().getSystemState().reportAccessibilitySettings(read());
}

// The text scale is how much larger the system draws body text, and macOS has no setting for the size of text.
AccessibilitySettings AppleAccessibility::read() {
#if TARGET_OS_OSX
    NSWorkspace* workspace = NSWorkspace.sharedWorkspace;
    return {.textScale = 1.0F, .reducedMotion = workspace.accessibilityDisplayShouldReduceMotion == YES, .highContrast = workspace.accessibilityDisplayShouldIncreaseContrast == YES, .reducedTransparency = workspace.accessibilityDisplayShouldReduceTransparency == YES, .screenReader = workspace.voiceOverEnabled == YES};
#else
    const TextCurve curve = readTextCurve();
    return {.textScale = curve.getFactor(), .textCurve = curve, .reducedMotion = UIAccessibilityIsReduceMotionEnabled() == YES, .highContrast = UIAccessibilityDarkerSystemColorsEnabled() == YES, .reducedTransparency = UIAccessibilityIsReduceTransparencyEnabled() == YES, .screenReader = UIAccessibilityIsVoiceOverRunning() == YES};
#endif
}

#if !TARGET_OS_OSX
// The large title, which tvOS lacks, draws the display family, and tvOS draws it with the first title instead.
UIFontTextStyle AppleAccessibility::getTextStyle(TextCurve::Family family) {
    switch (family) {
    case TextCurve::Family::Display:
#if TARGET_OS_TV
        return UIFontTextStyleTitle1;
#else
        return UIFontTextStyleLargeTitle;
#endif
    case TextCurve::Family::Headline:
        return UIFontTextStyleTitle1;
    case TextCurve::Family::Title:
        return UIFontTextStyleTitle3;
    case TextCurve::Family::Body:
        return UIFontTextStyleBody;
    case TextCurve::Family::Label:
        return UIFontTextStyleSubheadline;
    case TextCurve::Family::Caption:
        return UIFontTextStyleCaption1;
    }

    return UIFontTextStyleBody;
}

// Each family takes the sizes that the metrics of its text style give the samples at the preferred content size of the app, which is the table of that style for that size. The metrics round a scaled value to the pixels of the display scale of their traits, a third of a point on most iPhones, which suits a value of a layout and not the size of text, and which every size between two samples would take on. So the traits name a display scale whose pixels lie far below any pixel of a screen.
TextCurve AppleAccessibility::readTextCurve() {
    UITraitCollection* category = [UITraitCollection traitCollectionWithPreferredContentSizeCategory:UIApplication.sharedApplication.preferredContentSizeCategory];
    UITraitCollection* traits = [UITraitCollection traitCollectionWithTraitsFromCollections:@[ category, [UITraitCollection traitCollectionWithDisplayScale:kMetricsDisplayScale] ]];
    TextCurve curve;
    for (const auto& entry : TextCurve::kFamilyNames) {
        const TextCurve::Family family = entry.second;
        UIFontMetrics* metrics = [UIFontMetrics metricsForTextStyle:getTextStyle(family)];
        for (std::size_t sample = 0; sample < TextCurve::kSampleSizes.size(); ++sample) {
            const CGFloat scaled = [metrics scaledValueForValue:TextCurve::kSampleSizes[sample] compatibleWithTraitCollection:traits];
            curve.setSize(family, sample, static_cast<float>(scaled));
        }
    }

    return curve;
}
#endif

} // namespace haylen::platform
