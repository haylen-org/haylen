#import "platform/apple/AppleTurnScreen.hpp"

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
#include <numbers>

#include "platform/NativeWindow.hpp"

namespace haylen::platform {

bool AppleTurnScreen::isWindowShapeFree() noexcept {
    return true;
}

// The window fills its screen when it has the size of the screen in points, which a window that iPadOS shows beside others or that the person resized lacks.
bool AppleTurnScreen::isWindowFillingScreen() noexcept {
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

void AppleTurnScreen::hide() noexcept {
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
    const math::Color dark = value.darkBackground;
    UIColor* lightColor = toColor(text ? light.getContrastingColor() : light);
    UIColor* darkColor = toColor(text ? dark.getContrastingColor() : dark);

    // clang-format off
    return [UIColor colorWithDynamicProvider:^UIColor*(UITraitCollection* traits) {
        return traits.userInterfaceStyle == UIUserInterfaceStyleDark ? darkColor : lightColor;
    }];
    // clang-format on
}

// The symbol takes the color of the text from the tint of its view.
UIImage* AppleTurnScreen::makeSymbol(bool landscape) {
    UIGraphicsImageRenderer* renderer = [[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(kSymbolSize, kSymbolSize)];

    // clang-format off
    UIImage* image = [renderer imageWithActions:^(UIGraphicsImageRendererContext* context) {
        drawSymbol(context.CGContext, landscape);
    }];
    // clang-format on
    return [image imageWithRenderingMode:UIImageRenderingModeAlwaysTemplate];
}

// The symbol draws the lines of the turn screen of the web in a square of 96 units: a phone held upright with a home indicator at its bottom, between two arrows that turn it clockwise, turned a quarter for an app of landscape so its home indicator lies on the right.
void AppleTurnScreen::drawSymbol(CGContextRef context, bool landscape) {
    const CGFloat scale = kSymbolSize / kSymbolUnits;
    const CGFloat middle = kSymbolUnits / 2.0;
    CGContextScaleCTM(context, scale, scale);
    if (landscape) {
        CGContextTranslateCTM(context, middle, middle);
        CGContextRotateCTM(context, -std::numbers::pi / 2.0);
        CGContextTranslateCTM(context, -middle, -middle);
    }
    [UIColor.blackColor setStroke];

    UIBezierPath* phone = [UIBezierPath bezierPathWithRoundedRect:CGRectMake(32.0, 22.0, 32.0, 52.0) cornerRadius:6.0];
    phone.lineWidth = 4.0;
    [phone stroke];

    UIBezierPath* indicator = [UIBezierPath bezierPath];
    [indicator moveToPoint:CGPointMake(43.0, 66.5)];
    [indicator addLineToPoint:CGPointMake(53.0, 66.5)];
    indicator.lineWidth = 3.0;
    indicator.lineCapStyle = kCGLineCapRound;
    [indicator stroke];

    drawArrow(context, 0.0);
    drawArrow(context, std::numbers::pi);
}

// An arrow runs clockwise along a circle around the phone, from its upper left to its right, and the other one is the same arrow turned half a turn.
void AppleTurnScreen::drawArrow(CGContextRef context, CGFloat turn) {
    const CGFloat middle = kSymbolUnits / 2.0;
    CGContextSaveGState(context);
    CGContextTranslateCTM(context, middle, middle);
    CGContextRotateCTM(context, turn);
    CGContextTranslateCTM(context, -middle, -middle);

    UIBezierPath* arrow = [UIBezierPath bezierPathWithArcCenter:CGPointMake(middle, middle) radius:40.0 startAngle:-2.0 * std::numbers::pi / 3.0 endAngle:-std::numbers::pi / 9.0 clockwise:YES];
    [arrow moveToPoint:CGPointMake(77.43, 30.51)];
    [arrow addLineToPoint:CGPointMake(85.59, 34.32)];
    [arrow addLineToPoint:CGPointMake(89.4, 26.17)];
    arrow.lineWidth = 4.0;
    arrow.lineCapStyle = kCGLineCapRound;
    arrow.lineJoinStyle = kCGLineJoinRound;
    [arrow stroke];
    CGContextRestoreGState(context);
}

// The symbol shows a phone in the orientation that the app takes between arrows that turn it, and the caption says it in words, which Dynamic Type scales.
UIView* AppleTurnScreen::makeContent(const Request& value) {
    const bool landscape = value.orientation == TurnScreenClient::Orientation::Landscape;
    UIColor* textColor = toDynamicColor(value, true);

    UIImageView* symbol = [[UIImageView alloc] initWithImage:makeSymbol(landscape)];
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
