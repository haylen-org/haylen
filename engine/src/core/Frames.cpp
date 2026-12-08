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

} // namespace haylen::core
