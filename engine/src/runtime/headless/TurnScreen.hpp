#pragma once

#include <optional>

#include "haylen/platform/TurnScreenProvider.hpp"

namespace haylen::platform::headless {

// The turn screen of the headless runtime, whose window takes the orientations of the app, as the window of a phone does, until a test gives it the free shape of an iPad window, which fills its screen until the test says otherwise, through what its device keeps. It keeps what the engine shows, for the tests to read.
class TurnScreen final : public TurnScreenProvider {
  public:
    // The shape of the window: whether it takes any shape, as an iPad window does, and whether it fills its screen.
    struct Shape {
        bool free = false;
        bool fillingScreen = true;
    };

    explicit TurnScreen(const Shape& value) noexcept : shape(value) {}

    [[nodiscard]] bool isWindowShapeFree() noexcept override {
        return shape.free;
    }
    [[nodiscard]] bool isWindowFillingScreen() noexcept override {
        return shape.fillingScreen;
    }
    void show(const TurnScreenClient::Request& value) override {
        shown = value;
    }
    void hide() noexcept override {
        shown.reset();
    }

    [[nodiscard]] const std::optional<TurnScreenClient::Request>& getShown() const noexcept {
        return shown;
    }

  private:
    const Shape& shape;
    std::optional<TurnScreenClient::Request> shown;
};

} // namespace haylen::platform::headless
