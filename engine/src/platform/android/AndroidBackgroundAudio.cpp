#include "platform/android/AndroidBackgroundAudio.hpp"

#include "platform/android/JavaBridge.hpp"

namespace haylen::platform {

bool AndroidBackgroundAudio::isDeclared() noexcept {
    return JavaBridge::isBackgroundAudioDeclared();
}

void AndroidBackgroundAudio::setEnabled(bool value) noexcept {
    JavaBridge::setBackgroundAudio(value);
}

} // namespace haylen::platform
