#pragma once

#include <cstdint>
#include <optional>

#include "haylen/input/Touch.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::input {
class Input;
}

namespace haylen::ui {

class Context;

// Follows one finger that landed on the control, or the mouse when no finger is down, so several controls work at the same time on a touch screen. The finger or the mouse stays with the control until it lifts, wherever it moves, and the app never sees a finger that landed on a touch control. A control that takes sliding fingers also adopts a finger or the held mouse that moves onto it and lets it go when it moves off, so a thumb that slides from one button onto the next presses it, though never a finger that another control holds.
class PointerTracker final {
  public:
    [[nodiscard]] std::optional<math::Vec2> update(Context& context, const math::Rect& bounds, bool slideIn = false);

    [[nodiscard]] math::Vec2 getStart() const noexcept {
        return startPosition;
    }

    // Forgets the finger or mouse, so a control that shows again waits for a new press.
    void reset() noexcept;

  private:
    [[nodiscard]] static bool isLifted(const input::Touch& touch) noexcept;
    [[nodiscard]] static const input::Touch* findFinger(const input::Input& devices, std::uint64_t id) noexcept;
    [[nodiscard]] bool take(Context& context, const input::Touch& touch, const math::Rect& bounds, bool slideIn);

    std::optional<std::uint64_t> touchId;
    bool mouseHeld = false;
    math::Vec2 startPosition;
};

} // namespace haylen::ui
