#include "platform/android/AndroidBackgroundTime.hpp"

#include <utility>

#include "platform/android/AndroidRuntime.hpp"
#include "platform/android/JavaBridge.hpp"

namespace haylen::platform {

std::mutex AndroidBackgroundTime::mutex;
std::function<void()> AndroidBackgroundTime::expiry;

// Android refuses an expedited job once the app used up its quota of them.
bool AndroidBackgroundTime::begin(std::function<void()> expired) {
    {
        const std::scoped_lock lock(mutex);
        expiry = std::move(expired);
    }

    return JavaBridge::beginBackgroundHolds();
}

void AndroidBackgroundTime::end() {
    JavaBridge::endBackgroundHolds();
}

// The expiry runs without the lock, since it ends the time through `end`.
void AndroidBackgroundTime::expire() {
    std::function<void()> expired;
    {
        const std::scoped_lock lock(mutex);
        expired = expiry;
    }

    if (expired) {
        expired();
    }
}

void AndroidBackgroundTime::post(std::function<void()> task) {
    AndroidRuntime::get().runOnFrameThread(std::move(task));
}

} // namespace haylen::platform
