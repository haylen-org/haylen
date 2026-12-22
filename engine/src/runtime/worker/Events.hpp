#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

#include "haylen/input/MouseButton.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Pen.hpp"
#include "platform/Touches.hpp"

namespace haylen::platform::worker {

// Turns the input that the page reads over the canvas and posts to the worker into the events of the engine: the keys by their `code`, the mouse of pointer events, the fingers of touch pointers, the pens that touch or hover and the scrolls of wheels and trackpads. Positions arrive in CSS pixels of the canvas box and leave in framebuffer pixels, and the modifiers arrive as the bits of shift, control, alt and the super key, from the lowest.
class Events final {
  public:
    // The changes of a mouse pointer, in the order the page numbers them.
    enum class Mouse : std::uint8_t {
        Down,
        Up,
        Move,
    };

    // The changes of a pen that hovers, in the order the page numbers them.
    enum class Hover : std::uint8_t {
        Enter,
        Move,
        Leave,
    };

    [[nodiscard]] static std::optional<Event> translateKey(std::string_view code, bool down, bool repeat, int modifiers) noexcept;

    // The button is the one that changed, as the browser numbers it, and the movement is the motion since the last move, which a locked pointer reports alone, and which a move also reports as it is in its raw delta while the lock gives the raw movement of the mouse.
    [[nodiscard]] static std::optional<Event> translateMouse(Mouse change, int button, math::Vec2 position, math::Vec2 movement, int modifiers, float density, bool rawMotion) noexcept;

    // A precise device, such as a trackpad, scrolls by points of the page, and a wheel by its steps.
    [[nodiscard]] static Event translateScroll(math::Vec2 value, bool precise, int modifiers) noexcept;

    // A pen that touches the canvas is a touch with what it reports.
    [[nodiscard]] std::optional<Event> translateTouch(std::uint64_t id, Touches::Phase phase, math::Vec2 position, int modifiers, float density, const std::optional<Pen>& pen);

    // A pen that hovers above the canvas enters, moves the pointer and leaves.
    [[nodiscard]] static Event translateHover(Hover change, math::Vec2 position, int modifiers, float density, const Pen& pen) noexcept;

    // What a pen of a pointer event of the page reports: its pressure from 0 to 1, its tilts in degrees and the turn of its barrel clockwise from 0 to 359 degrees.
    [[nodiscard]] static Pen readPen(float pressure, math::Vec2 tilt, float twist) noexcept;

  private:
    [[nodiscard]] static std::optional<input::MouseButton> toMouseButton(int button) noexcept;

    Touches touches;
};

} // namespace haylen::platform::worker
