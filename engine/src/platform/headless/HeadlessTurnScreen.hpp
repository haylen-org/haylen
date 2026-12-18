#pragma once

#include <optional>

#include "haylen/platform/TurnScreenProvider.hpp"

namespace haylen::platform {

// The turn screen of the headless runtime, whose window takes the orientations of the app, as the window of a phone does, until a test gives it the free shape of an iPad window, which fills its screen until the test says otherwise. It keeps what the engine shows, for the tests to read.
class HeadlessTurnScreen final : public TurnScreenProvider {
  public:
    [[nodiscard]] bool isWindowShapeFree() noexcept override {
        return shapeFree;
    }
    [[nodiscard]] bool isWindowFillingScreen() noexcept override {
        return fillingScreen;
    }
    void show(const TurnScreenClient::Request& value) override {
        shown = value;
    }
    void hide() noexcept override {
        shown.reset();
    }

    void setWindowShapeFree(bool value) noexcept {
        shapeFree = value;
    }
    void setWindowFillingScreen(bool value) noexcept {
        fillingScreen = value;
    }
    [[nodiscard]] const std::optional<TurnScreenClient::Request>& getShown() const noexcept {
        return shown;
    }

  private:
    bool shapeFree = false;
    bool fillingScreen = true;
    std::optional<TurnScreenClient::Request> shown;
};

} // namespace haylen::platform
