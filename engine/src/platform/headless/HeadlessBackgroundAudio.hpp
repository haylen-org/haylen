#pragma once

#include "haylen/platform/BackgroundAudioProvider.hpp"

namespace haylen::platform {

// The audio of apps in the background of the headless runtime, which keeps every app running in the background, as a desktop does, until a test makes the app undeclared through what its device keeps, and keeps what the engine asked for, for the tests to read.
class HeadlessBackgroundAudio final : public BackgroundAudioProvider {
  public:
    explicit HeadlessBackgroundAudio(const bool& value) noexcept : declared(value) {}

    [[nodiscard]] bool isDeclared() noexcept override {
        return declared;
    }

    void setEnabled(bool value) noexcept override {
        enabled = value;
    }

    [[nodiscard]] bool isEnabled() const noexcept {
        return enabled;
    }

  private:
    const bool& declared;
    bool enabled = false;
};

} // namespace haylen::platform
