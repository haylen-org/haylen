#pragma once

#include <memory>

#include "haylen/platform/BackgroundAudioProvider.hpp"
#include "runtime/android/Jni.hpp"

namespace haylen::platform::android {

// The audio of an app in the background on Android, whose process keeps running there with the frames of the runtime while the foreground service of the type `mediaPlayback` that the manifest of the app declares runs, so Android never freezes it there.
class BackgroundAudio final : public BackgroundAudioProvider {
  public:
    explicit BackgroundAudio(std::shared_ptr<Jni> value);

    [[nodiscard]] bool isDeclared() noexcept override;
    void setEnabled(bool value) noexcept override;

  private:
    std::shared_ptr<Jni> jni;
    Jni::Method declaredMethod;
    Jni::Method setEnabledMethod;
};

} // namespace haylen::platform::android
