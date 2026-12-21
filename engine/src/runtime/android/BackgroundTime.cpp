#include "runtime/android/BackgroundTime.hpp"

#include <utility>

#include "runtime/android/Runtime.hpp"

namespace haylen::platform::android {

BackgroundTime::BackgroundTime(std::shared_ptr<Jni> value, std::shared_ptr<Runtime> frames) : jni(std::move(value)), runtime(std::move(frames)) {
    const jclass backgroundHolds = jni->findClass("dev/haylen/HaylenBackgroundHolds");
    beginMethod = jni->findMethod(backgroundHolds, "begin", "()Z");
    endMethod = jni->findMethod(backgroundHolds, "end", "()V");
}

// Android refuses an expedited job once the app used up its quota of them.
bool BackgroundTime::begin(std::function<void()> expired) {
    {
        const std::scoped_lock lock(mutex);
        expiry = std::move(expired);
    }

    return jni->callBoolean(beginMethod).value_or(false);
}

void BackgroundTime::end() {
    jni->call(endMethod);
}

// The expiry runs without the lock, since it ends the time through `end`.
void BackgroundTime::expire() {
    std::function<void()> expired;
    {
        const std::scoped_lock lock(mutex);
        expired = expiry;
    }

    if (expired) {
        expired();
    }
}

void BackgroundTime::post(std::function<void()> task) {
    runtime->runOnFrameThread(std::move(task));
}

} // namespace haylen::platform::android
