#include "runtime/FrameDriverService.hpp"

#include <utility>

namespace haylen::platform {

void FrameDriverService::setFrameRate(std::int32_t framesPerSecond) noexcept {
    gate.setTarget(framesPerSecond);
}

// An offer that plays no frame keeps its seconds for the frame that plays next, so the app advances by the whole time between its frames.
FrameDriverClient::Start FrameDriverService::offer(double time, double seconds) noexcept {
    pending += seconds;
    if (!gate.takeFrame(time)) {
        return {.plays = false, .seconds = 0.0};
    }

    return {.plays = true, .seconds = std::exchange(pending, 0.0)};
}

double FrameDriverService::getWaitSeconds(double time) noexcept {
    return gate.getWaitSeconds(time);
}

} // namespace haylen::platform
