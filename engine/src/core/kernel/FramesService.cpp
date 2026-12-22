#include "core/kernel/FramesService.hpp"

#include <stdexcept>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::core {

void FramesService::requestFrame(HaylenOwner target) {
    frames.requestFrame(lifetimes.toLifetime(target));
}

void FramesService::requestFrameAfter(HaylenOwner target, double seconds) {
    const Lifetime owner = lifetimes.toLifetime(target);
    try {
        frames.requestFrameAfter(owner, seconds);
    } catch (const std::invalid_argument& failure) {
        throw ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

void FramesService::markIncomplete() noexcept {
    frames.markIncomplete();
}

FramesClient::Marker FramesService::getMarker() noexcept {
    const Frames::Marker marker = frames.getMarker();
    return {.frame = marker.frame, .stage = marker.stage, .drawn = marker.drawn, .next = nullptr};
}

} // namespace haylen::core
