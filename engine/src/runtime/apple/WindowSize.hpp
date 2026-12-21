#pragma once

#include <TargetConditionals.h>

#if TARGET_OS_VISION
#include "haylen/platform/WindowSizeProvider.hpp"

namespace haylen::platform::apple {

// The size of the window of a visionOS app, which the person resizes in the space around them and the app asks for through the geometry preferences of its scene. Everything runs on the main thread.
class WindowSize final : public WindowSizeProvider {
  public:
    void requestSize(math::Vec2 points) noexcept override;
};

} // namespace haylen::platform::apple
#endif
