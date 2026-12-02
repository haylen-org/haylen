#pragma once

#include <TargetConditionals.h>

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
#import <UIKit/UIKit.h>

#include "haylen/math/Color.hpp"
#include "haylen/port/TurnScreenService.hpp"

namespace haylen::platform {

// The turn screen of an iPad, whose system turns and resizes the window of every app with the device and the person. It covers the window of the app with the symbol of an iPad in the orientation that the app takes and a caption that asks the person to turn the device, over the background of the splash, so screen readers read it and the touches and the pointer stay on it while the app runs under it.
class AppleTurnScreen final : public port::TurnScreenService {
  public:
    [[nodiscard]] bool isWindowShapeFree() override;
    [[nodiscard]] bool isWindowFillingScreen() override;
    void show(const Request& value) override;
    void hide() override;

  private:
    static constexpr CGFloat kSymbolSize = 72.0;

    [[nodiscard]] static UIColor* toColor(const math::Color& value);
    [[nodiscard]] static UIColor* toDynamicColor(const Request& value, bool text);
    [[nodiscard]] static UIView* makeContent(const Request& value);

    UIView* cover = nil;
};

} // namespace haylen::platform
#endif
