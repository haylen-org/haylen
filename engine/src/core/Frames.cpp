#include "haylen/core/Frames.hpp"

#include <algorithm>

namespace haylen::core {

// An owner that asks in every frame holds one request.
void Frames::requestFrame(const Lifetime& owner) {
    if (std::ranges::find(requests, owner) == requests.end()) {
        requests.push_back(owner);
    }
}

void Frames::markIncomplete() noexcept {
    incomplete = true;
}

bool Frames::takeRequests() noexcept {
    const bool requested = std::ranges::any_of(requests, [](const Lifetime& owner) { return !owner.isEnded(); });
    requests.clear();
    return requested;
}

void Frames::beginDrawing() noexcept {
    incomplete = false;
}

void Frames::beginFrame() noexcept {
    frame.fetch_add(1, std::memory_order_release);
}

void Frames::enterStage(HaylenName value) noexcept {
    stage.store(value, std::memory_order_release);
}

void Frames::endFrame(bool drew) noexcept {
    stage.store(0, std::memory_order_release);
    if (drew) {
        drawn.store(frame.load(std::memory_order_relaxed), std::memory_order_release);
    }
}

// Each marker is read on its own, so a reader on another thread may see the frame of one moment and the stage of the next.
Frames::Marker Frames::getMarker() const noexcept {
    return {.frame = frame.load(std::memory_order_acquire), .stage = stage.load(std::memory_order_acquire), .drawn = drawn.load(std::memory_order_acquire)};
}

} // namespace haylen::core
