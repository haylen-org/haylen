#pragma once

#include <array>

#include "haylen/input/GamepadState.hpp"

namespace haylen::platform {

// The two triggers of one connected gamepad as its platform reports each of their changes. A pull that begins and ends between two frames still reaches the app for one frame, as far as it went, and so does a release between two pulls.
class GamepadTriggers final {
  public:
    enum class Side : unsigned char { Left, Right };

    void set(Side side, float value) noexcept;

    // Writes how far each trigger is pulled in this frame and begins the next one.
    void take(input::GamepadState& state) noexcept;

  private:
    // Where a trigger is, how far it went to both ends since the last frame and what that frame showed.
    struct Way {
        float current = 0.0F;
        float lowest = 0.0F;
        float highest = 0.0F;
        float shown = 0.0F;

        [[nodiscard]] float take() noexcept;
    };

    std::array<Way, 2> ways{};
};

} // namespace haylen::platform
