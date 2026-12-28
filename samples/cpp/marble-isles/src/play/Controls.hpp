#pragma once

#include <optional>

#include "haylen/core/Engine.hpp"
#include "haylen/math/Vec2.hpp"

namespace marble {

// What the player asks for in a frame, from every device alike. The actions of `input/actions.json` cover the keyboard, the gamepads, the remotes and the touch controls, and a held mouse steers toward where it moved since the press.
class Controls final {
  public:
    explicit Controls(haylen::core::Engine& owner) : engine(owner) {}

    void read();

    // The direction on the screen, right and down, with a length from 0 to 1.
    [[nodiscard]] haylen::math::Vec2 getDirection() const noexcept {
        return direction;
    }

    // The points that the view turns by, from the right stick.
    [[nodiscard]] float getLook() const noexcept {
        return look;
    }
    [[nodiscard]] bool isHopping() const noexcept {
        return hop;
    }
    [[nodiscard]] bool isPausing() const noexcept {
        return pause;
    }

  private:
    // The way of the mouse in points that steers with full strength.
    static constexpr float kMouseReach = 130.0F;

    [[nodiscard]] haylen::math::Vec2 readMouse();

    haylen::core::Engine& engine;
    std::optional<haylen::math::Vec2> held;
    haylen::math::Vec2 direction;
    float look = 0.0F;
    bool hop = false;
    bool pause = false;
};

} // namespace marble
