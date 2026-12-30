#pragma once

#include <optional>

namespace haylen::input {

// Settings of the input that an owner changes for a while with `Input::addSettings`, such as a drawing screen that takes shorter swipes. It changes only the settings that it names, over those of the app and of the owners before it.
struct Settings {
    // The settings of `GestureRecognizer`, which act while the plugin `haylen.input.gestures` runs.
    struct Gestures {
        std::optional<float> tapMaxDuration{};
        std::optional<float> tapMaxMovement{};
        std::optional<float> doubleTapInterval{};
        std::optional<float> doubleTapDistance{};
        std::optional<float> doubleClickInterval{};
        std::optional<float> doubleClickDistance{};
        std::optional<float> longPressDuration{};
        std::optional<float> swipeMinDistance{};
        std::optional<float> swipeMaxDuration{};
        std::optional<bool> mouse{};

        [[nodiscard]] bool operator==(const Gestures& other) const = default;
    };

    std::optional<float> gamepadDeadZone{};
    std::optional<float> scrollSpeed{};
    std::optional<bool> mouseAsTouch{};
    std::optional<bool> touchAsMouse{};
    std::optional<bool> touchResampling{};
    Gestures gestures{};
};

} // namespace haylen::input
