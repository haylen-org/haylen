#include "core/kernel/FramesService.hpp"

#include "core/kernel/LifetimesService.hpp"

namespace haylen::core {

void FramesService::requestFrame(HaylenOwner target) {
    frames.requestFrame(lifetimes.toLifetime(target));
}

void FramesService::markIncomplete() noexcept {
    frames.markIncomplete();
}

FramesClient::Marker FramesService::getMarker() noexcept {
    const Frames::Marker marker = frames.getMarker();
    return {.frame = marker.frame, .stage = marker.stage, .drawn = marker.drawn, .next = nullptr};
}

} // namespace haylen::core
