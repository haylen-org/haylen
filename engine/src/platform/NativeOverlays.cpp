#include "platform/NativeOverlays.hpp"

#include <algorithm>

#include "haylen/core/Log.hpp"

namespace haylen::platform {

NativeOverlays::NativeOverlays(Scale value) noexcept : scale(value) {}

void NativeOverlays::reserveInsets(std::string_view key, const math::Insets& insets) {
    const math::Insets reserved{.left = std::max(0.0F, insets.left), .top = std::max(0.0F, insets.top), .right = std::max(0.0F, insets.right), .bottom = std::max(0.0F, insets.bottom)};
    const std::scoped_lock lock(mutex);
    reservations.insert_or_assign(std::string(key), reserved);
}

void NativeOverlays::releaseInsets(std::string_view key) {
    const std::scoped_lock lock(mutex);
    if (const auto found = reservations.find(key); found != reservations.end()) {
        reservations.erase(found);
    }
}

math::Insets NativeOverlays::getReservedInsets() const {
    math::Insets largest;
    {
        const std::scoped_lock lock(mutex);
        for (const auto& [key, insets] : reservations) {
            largest = {.left = std::max(largest.left, insets.left), .top = std::max(largest.top, insets.top), .right = std::max(largest.right, insets.right), .bottom = std::max(largest.bottom, insets.bottom)};
        }
    }

    if (largest == math::Insets{}) {
        return largest;
    }

    const float pixels = scale();
    return {.left = largest.left * pixels, .top = largest.top * pixels, .right = largest.right * pixels, .bottom = largest.bottom * pixels};
}

void NativeOverlays::coverApp() {
    const std::scoped_lock lock(mutex);
    ++covers;
}

void NativeOverlays::uncoverApp() {
    {
        const std::scoped_lock lock(mutex);
        if (covers > 0) {
            --covers;
            return;
        }
    }

    core::Log::error("A native view uncovered the app without covering it first.");
}

bool NativeOverlays::isAppCovered() const {
    const std::scoped_lock lock(mutex);
    return covers > 0;
}

} // namespace haylen::platform
