#pragma once

#include "haylen/platform/BackgroundAudioProvider.hpp"

namespace haylen::platform {

// The audio of an app in the background on Android, whose process keeps running there with the frames of the runtime while the foreground service of the type `mediaPlayback` that the manifest of the app declares runs, so Android never freezes it there.
class AndroidBackgroundAudio final : public BackgroundAudioProvider {
  public:
    [[nodiscard]] bool isDeclared() noexcept override;
    void setEnabled(bool value) noexcept override;
};

} // namespace haylen::platform
