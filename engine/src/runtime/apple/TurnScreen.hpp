#pragma once

#include <TargetConditionals.h>

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
#import <UIKit/UIKit.h>

#include "haylen/math/Color.hpp"
#include "haylen/platform/TurnScreenProvider.hpp"

namespace haylen::platform::apple {

// The turn screen of an iPad, whose system turns and resizes the window of every app with the device and the person. It covers the window of the app with the symbol of a device in the orientation that the app takes and a caption that asks the person to turn the device, over the background of the splash, so screen readers read it and the touches and the pointer stay on it while the app runs under it.
class TurnScreen final : public TurnScreenProvider {
  public:
    using Request = TurnScreenClient::Request;

    [[nodiscard]] bool isWindowShapeFree() noexcept override;
    [[nodiscard]] bool isWindowFillingScreen() noexcept override;
    void show(const Request& value) override;
    void hide() noexcept override;

  private:
    static constexpr CGFloat kSymbolSize = 72.0;
    static constexpr CGFloat kSymbolUnits = 96.0;

    [[nodiscard]] static UIImage* makeSymbol(bool landscape);
    static void drawSymbol(CGContextRef context, bool landscape);
    static void drawArrow(CGContextRef context, CGFloat turn);
    [[nodiscard]] static UIColor* toColor(const math::Color& value);
    [[nodiscard]] static UIColor* toDynamicColor(const Request& value, bool text);
    [[nodiscard]] static UIView* makeContent(const Request& value);

    UIView* cover = nil;
};

} // namespace haylen::platform::apple
#endif
