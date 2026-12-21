#include "platform/android/AndroidBackgroundAudio.hpp"

#include <utility>

namespace haylen::platform {

AndroidBackgroundAudio::AndroidBackgroundAudio(std::shared_ptr<AndroidJni> value) : jni(std::move(value)) {
    const jclass backgroundAudio = jni->findClass("dev/haylen/HaylenBackgroundAudio");
    declaredMethod = jni->findMethod(backgroundAudio, "isDeclared", "()Z");
    setEnabledMethod = jni->findMethod(backgroundAudio, "setEnabled", "(Z)V");
}

bool AndroidBackgroundAudio::isDeclared() noexcept {
    return jni->callBoolean(declaredMethod).value_or(false);
}

void AndroidBackgroundAudio::setEnabled(bool value) noexcept {
    jni->call(setEnabledMethod, {{.z = AndroidJni::toBoolean(value)}});
}

} // namespace haylen::platform
