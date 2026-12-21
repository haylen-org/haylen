#pragma once

#include <memory>

#include "haylen/platform/BackgroundAudioProvider.hpp"
#include "platform/android/AndroidJni.hpp"

namespace haylen::platform {

// The audio of an app in the background on Android, whose process keeps running there with the frames of the runtime while the foreground service of the type `mediaPlayback` that the manifest of the app declares runs, so Android never freezes it there.
class AndroidBackgroundAudio final : public BackgroundAudioProvider {
  public:
    explicit AndroidBackgroundAudio(std::shared_ptr<AndroidJni> value);

    [[nodiscard]] bool isDeclared() noexcept override;
    void setEnabled(bool value) noexcept override;

  private:
    std::shared_ptr<AndroidJni> jni;
    AndroidJni::Method declaredMethod;
    AndroidJni::Method setEnabledMethod;
};

} // namespace haylen::platform
