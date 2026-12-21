#include "runtime/android/FramePacer.hpp"

#include <algorithm>
#include <cmath>

namespace haylen::platform::android {

bool FramePacer::takeTick(double now) noexcept {
    if (!isTicking() || now < nextTick) {
        return false;
    }

    nextTick = now + kTickSeconds;
    return true;
}

int FramePacer::getWaitMilliseconds(double now) const noexcept {
    if (!isTicking()) {
        return -1;
    }

    return std::max(0, static_cast<int>(std::ceil((nextTick - now) * 1000.0)));
}

double FramePacer::takeElapsed(double now) noexcept {
    const double elapsed = last ? std::max(0.0, now - *last) : 0.0;
    last = now;
    return elapsed;
}

} // namespace haylen::platform::android
