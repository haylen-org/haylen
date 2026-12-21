#include "platform/android/AndroidBackgroundTime.hpp"

#include <utility>

#include "platform/android/AndroidRuntime.hpp"

namespace haylen::platform {

AndroidBackgroundTime::AndroidBackgroundTime(std::shared_ptr<AndroidJni> value, std::shared_ptr<AndroidRuntime> frames) : jni(std::move(value)), runtime(std::move(frames)) {
    const jclass backgroundHolds = jni->findClass("dev/haylen/HaylenBackgroundHolds");
    beginMethod = jni->findMethod(backgroundHolds, "begin", "()Z");
    endMethod = jni->findMethod(backgroundHolds, "end", "()V");
}

// Android refuses an expedited job once the app used up its quota of them.
bool AndroidBackgroundTime::begin(std::function<void()> expired) {
    {
        const std::scoped_lock lock(mutex);
        expiry = std::move(expired);
    }

    return jni->callBoolean(beginMethod).value_or(false);
}

void AndroidBackgroundTime::end() {
    jni->call(endMethod);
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
    runtime->runOnFrameThread(std::move(task));
}

} // namespace haylen::platform
