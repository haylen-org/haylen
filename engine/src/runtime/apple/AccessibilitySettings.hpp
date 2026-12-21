#pragma once

#include <TargetConditionals.h>

#if !TARGET_OS_OSX
#import <UIKit/UIKit.h>
#endif

#include "haylen/platform/AccessibilitySettings.hpp"
#include "haylen/platform/TextCurve.hpp"
#include "runtime/SystemObserver.hpp"
#include "runtime/apple/Notifications.hpp"

namespace haylen::platform::apple {

// Follows the accessibility settings of the system: the display options of `NSWorkspace` on macOS, whose VoiceOver state the application delegate follows with key-value observing and reports through `report`, and the settings of `UIAccessibility` with the preferred content size of the app on iOS, iPadOS, tvOS, visionOS and Mac Catalyst. No Apple platform forces the colors of apps, so Increase Contrast reports only the higher contrast.
class AccessibilitySettings final : public SystemObserver {
  public:
    void observe() override;
    void stop() override;

    static void report();

  private:
    [[nodiscard]] static platform::AccessibilitySettings read();

#if !TARGET_OS_OSX
    // The display scale of the traits that the engine reads the metrics of the text styles with.
    static constexpr CGFloat kMetricsDisplayScale = 1000.0;

    // The text style of Dynamic Type whose metrics scale a family of text.
    [[nodiscard]] static UIFontTextStyle getTextStyle(TextCurve::Family family);
    [[nodiscard]] static UITraitCollection* getMetricsTraits();
    [[nodiscard]] static TextCurve readTextCurve();
#endif

    Notifications notifications;
};

} // namespace haylen::platform::apple
