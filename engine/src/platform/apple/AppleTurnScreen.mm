#import "platform/apple/AppleTurnScreen.hpp"

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
#include "platform/NativeWindow.hpp"

namespace haylen::platform {

bool AppleTurnScreen::isWindowShapeFree() {
    return true;
}

// The window fills its screen when it has the size of the screen in points, which a window that iPadOS shows beside others or that the person resized lacks.
bool AppleTurnScreen::isWindowFillingScreen() {
    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    if (window == nil || window.windowScene == nil) {
        return false;
    }

    return CGSizeEqualToSize(window.bounds.size, window.windowScene.screen.bounds.size);
}

// The cover lies on the window above the view of the app and the launch screen, so it hides both and takes the touches and the pointer, and a screen reader moves only inside it.
void AppleTurnScreen::show(const Request& value) {
    hide();

    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    if (window == nil) {
        return;
    }

    cover = [[UIView alloc] initWithFrame:window.bounds];
    cover.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    cover.backgroundColor = toDynamicColor(value, false);
    cover.accessibilityViewIsModal = YES;

    UIView* content = makeContent(value);
    [cover addSubview:content];
    [NSLayoutConstraint activateConstraints:@[
        [content.centerXAnchor constraintEqualToAnchor:cover.safeAreaLayoutGuide.centerXAnchor],
        [content.centerYAnchor constraintEqualToAnchor:cover.safeAreaLayoutGuide.centerYAnchor],
        [content.widthAnchor constraintLessThanOrEqualToAnchor:cover.safeAreaLayoutGuide.widthAnchor multiplier:0.8],
    ]];
    [window addSubview:cover];
    UIAccessibilityPostNotification(UIAccessibilityScreenChangedNotification, content);
}

void AppleTurnScreen::hide() {
    if (cover == nil) {
        return;
    }

    [cover removeFromSuperview];
    cover = nil;
    UIAccessibilityPostNotification(UIAccessibilityScreenChangedNotification, nil);
}

UIColor* AppleTurnScreen::toColor(const math::Color& value) {
    return [UIColor colorWithRed:value.r green:value.g blue:value.b alpha:1.0];
}

// The background follows the theme of the system as the splash does, and the text takes black or white, whichever reads better on it.
UIColor* AppleTurnScreen::toDynamicColor(const Request& value, bool text) {
    const math::Color light = value.background;
    const math::Color dark = value.darkBackground.value_or(value.background);
    UIColor* lightColor = toColor(text ? light.getContrastingColor() : light);
    UIColor* darkColor = toColor(text ? dark.getContrastingColor() : dark);

    // clang-format off
    return [UIColor colorWithDynamicProvider:^UIColor*(UITraitCollection* traits) {
        return traits.userInterfaceStyle == UIUserInterfaceStyleDark ? darkColor : lightColor;
    }];
    // clang-format on
}

// The symbol shows an iPad in the orientation that the app takes, and the caption says it in words, which Dynamic Type scales.
UIView* AppleTurnScreen::makeContent(const Request& value) {
    const bool landscape = value.orientation == Orientation::Landscape;
    UIColor* textColor = toDynamicColor(value, true);

    UIImageSymbolConfiguration* size = [UIImageSymbolConfiguration configurationWithPointSize:kSymbolSize weight:UIImageSymbolWeightRegular];
    UIImageView* symbol = [[UIImageView alloc] initWithImage:[UIImage systemImageNamed:landscape ? @"ipad.landscape" : @"ipad" withConfiguration:size]];
    symbol.tintColor = textColor;
    symbol.isAccessibilityElement = NO;

    UILabel* caption = [[UILabel alloc] init];
    caption.text = landscape ? @"Turn your device to landscape." : @"Turn your device to portrait.";
    caption.font = [UIFont preferredFontForTextStyle:UIFontTextStyleTitle3];
    caption.adjustsFontForContentSizeCategory = YES;
    caption.textColor = textColor;
    caption.textAlignment = NSTextAlignmentCenter;
    caption.numberOfLines = 0;

    UIStackView* content = [[UIStackView alloc] initWithArrangedSubviews:@[ symbol, caption ]];
    content.axis = UILayoutConstraintAxisVertical;
    content.alignment = UIStackViewAlignmentCenter;
    content.spacing = 16.0;
    content.translatesAutoresizingMaskIntoConstraints = NO;
    return content;
}

} // namespace haylen::platform
#endif
