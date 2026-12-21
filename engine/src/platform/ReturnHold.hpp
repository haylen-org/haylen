#pragma once

#include <cstdint>
#include <vector>

#include "haylen/math/Vec2.hpp"
#include "haylen/platform/ReturnHoldGestures.hpp"

namespace haylen::input {
class Input;
struct GamepadState;
} // namespace haylen::input

namespace haylen::platform {

struct Event;

// The hold that leaves an app that another app launched, through the gestures of `ReturnHoldGestures` that are on: Escape held on a keyboard, play and pause held on a TV remote, which presses the key `pause`, Menu and Options of one gamepad, its Start and Select buttons, held together, three fingers held still on a touch screen, and the back button of a TV remote held, which presses Escape from a back button. A back button counts only when the platform reports its press and its release, so a back that reaches the app as one press never fills it. The app receives the same input as always, and only a press held for the whole hold leaves it.
class ReturnHold final {
  public:
    static constexpr float kSeconds = 1.5F;

    // A hold shows its progress only after this long, so a short press shows nothing.
    static constexpr float kHintDelay = 0.3F;

    static constexpr int kFingers = 3;

    // How far a finger of the hold moves, in the points of the screen, before the hold counts as a gesture of the app.
    static constexpr float kFingerTravel = 24.0F;

    // Counts only the gestures that are on, which the launcher and the launched app chose.
    void setGestures(const ReturnHoldGestures& value) noexcept {
        gestures = value;
    }

    // Follows the keys and the fingers of an event, whose positions take the scale of pixels to the points of the screen.
    void handleEvent(const Event& event, float pointScale);

    // Forgets the keys and the fingers that hold, for a window that lost the focus or went to the background and hears none of them end.
    void cancel() noexcept;

    // Counts the seconds that passed while a hold lasts, with the gamepads of the frame, and returns whether the hold just completed.
    [[nodiscard]] bool update(float seconds, const input::Input& input);

    // How far the hold is, from 0 to 1, once it lasted longer than the delay of the hint, or 0.
    [[nodiscard]] float getProgress() const noexcept;

    // Whether a hold lasts that has not completed yet.
    [[nodiscard]] bool isPending() const noexcept {
        return held > 0.0F && !completed;
    }

  private:
    struct Finger {
        std::uint64_t id = 0;
        math::Vec2 start;
        bool still = true;
    };

    [[nodiscard]] static bool isCombinationHeld(const input::GamepadState& gamepad) noexcept;
    [[nodiscard]] bool isHolding(const input::Input& input) const noexcept;

    ReturnHoldGestures gestures{};
    std::vector<Finger> fingers;
    bool escapeHeld = false;
    bool pauseHeld = false;
    bool backHeld = false;
    float held = 0.0F;
    bool completed = false;
};

} // namespace haylen::platform
