#include "runtime/android/BackgroundAudio.hpp"

#include <utility>

namespace haylen::platform::android {

BackgroundAudio::BackgroundAudio(std::shared_ptr<Jni> value) : jni(std::move(value)) {
    const jclass backgroundAudio = jni->findClass("dev/haylen/HaylenBackgroundAudio");
    declaredMethod = jni->findMethod(backgroundAudio, "isDeclared", "()Z");
    setEnabledMethod = jni->findMethod(backgroundAudio, "setEnabled", "(Z)V");
}

bool BackgroundAudio::isDeclared() noexcept {
    return jni->callBoolean(declaredMethod).value_or(false);
}

void BackgroundAudio::setEnabled(bool value) noexcept {
    jni->call(setEnabledMethod, {{.z = Jni::toBoolean(value)}});
}

} // namespace haylen::platform::android
