#pragma once

#include <cstdint>
#include <optional>
#include <utility>

#include "haylen/math/Vec2.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "haylen/ui/input/PointerState.hpp"

namespace haylen::ui {

// Follows the pointer that holds a touch control, from the press that the control won in the gesture arena, or the pointer that slid onto it, until the pointer goes up, is cancelled or slides off. The GUI layer hands the control only the events of the pointers it holds, so several controls follow several fingers at the same time, and the control keeps the first pointer that reached it while a second one slides onto it.
class PointerTracker final {
  public:
    void follow(const PointerEvent& event) noexcept;

    // Goes on with the press that held the control this one takes the place of.
    void resume(const PointerState::Press& press) noexcept;

    // Where the pointer is in UI units while it holds the control, and where it went down on it.
    [[nodiscard]] std::optional<math::Vec2> getPosition() const noexcept {
        return position;
    }
    [[nodiscard]] math::Vec2 getStart() const noexcept {
        return startPosition;
    }

    // Whether a pointer pressed the control since the last call, which tells a control that reads its pointer once a frame of a tap that is already over.
    [[nodiscard]] bool takeLanding() noexcept {
        return std::exchange(landed, false);
    }

    // Forgets the pointer, so a control that shows again waits for a new press.
    void reset() noexcept;

  private:
    [[nodiscard]] bool isHolding(const PointerEvent& event) const noexcept {
        return position && event.device == device && event.id == pointer;
    }

    std::optional<math::Vec2> position;
    math::Vec2 startPosition;
    PointerEvent::Device device = PointerEvent::Device::Mouse;
    std::uint64_t pointer = 0;
    bool landed = false;
};

} // namespace haylen::ui
