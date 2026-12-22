#pragma once

#include <cstdint>

#include "haylen/platform/FrameDriverClient.hpp"
#include "haylen/platform/FrameDriverProvider.hpp"
#include "runtime/FrameRateGate.hpp"

namespace haylen::platform {

// The driver of the engine, which the process provides as `haylen.platform.FrameDriver` through the plugin of the runtime: it plays the offers of the platform that the frame rate of the app keeps and advances each frame by the seconds of the offers since the frame before it. It runs on the frame thread.
class FrameDriverService final : public FrameDriverProvider {
  public:
    void setFrameRate(std::int32_t framesPerSecond) noexcept override;
    [[nodiscard]] FrameDriverClient::Start offer(double time, double seconds) noexcept override;
    [[nodiscard]] double getWaitSeconds(double time) noexcept override;

  private:
    FrameRateGate gate;

    // The seconds of the offers since the last frame that played.
    double pending = 0.0;
};

} // namespace haylen::platform
