#include "haylen/core/Frames.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace haylen::core {

// An owner that asks in every frame holds one request.
void Frames::requestFrame(const Lifetime& owner) {
    if (std::ranges::find(requests, owner) == requests.end()) {
        requests.push_back(owner);
    }
}

// The earlier of two moments of one owner wins, so a later request never delays a change that an earlier one waits for.
void Frames::requestFrameAfter(const Lifetime& owner, double seconds) {
    if (!std::isfinite(seconds) || seconds < 0.0) {
        throw std::invalid_argument("A frame request waits for a finite number of seconds, zero or more.");
    }

    const double at = time + seconds;
    const auto found = std::ranges::find(wakes, owner, &Wake::owner);
    if (found == wakes.end()) {
        wakes.push_back({.owner = owner, .time = at});
        return;
    }

    found->time = std::min(found->time, at);
}

void Frames::markIncomplete() noexcept {
    incomplete = true;
}

// A timed request leaves once its moment came or its owner ended, and the others wait.
bool Frames::takeRequests() noexcept {
    bool requested = std::ranges::any_of(requests, [](const Lifetime& owner) { return !owner.isEnded(); });
    requests.clear();

    // clang-format off
    const auto due = std::ranges::remove_if(wakes, [this, &requested](const Wake& wake) {
        if (wake.owner.isEnded()) {
            return true;
        }

        const bool came = wake.time <= time;
        requested = requested || came;
        return came;
    });
    // clang-format on
    wakes.erase(due.begin(), due.end());
    return requested;
}

void Frames::beginDrawing() noexcept {
    incomplete = false;
}

void Frames::beginFrame(double seconds, bool drawable) noexcept {
    if (drawable) {
        time += seconds;
    }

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
