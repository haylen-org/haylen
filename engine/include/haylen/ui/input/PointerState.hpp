#pragma once

#include <cstdint>
#include <optional>

#include "haylen/input/MouseButton.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/input/GestureArena.hpp"
#include "haylen/ui/input/PointerEvent.hpp"

namespace haylen::ui {

// What a node, or an area of the UI that is no node, knows of the pointers that the GUI layer hands it, which its kind reads while it draws: whether the mouse or a pen hovers it and which of its parts, the press that went down on it, from the frame it went down to the frame it ended, and the second finger of a pinch on it. A part is a piece of the owner that a press presses on its own, such as the arrow of a stepper, named by the id the owner gives it, and 0 names the owner as a whole. The GUI layer applies every event it hands the owner, the owner settles the state once it drew, so a press that went down and ended between two frames still shows its tap once and holds the owner for one frame, which a slider or a drag follows to where it ended, and the state keeps no storage of its own, so a frame that changes it allocates nothing.
class PointerState final {
  public:
    // A press in UI units: the pointer that holds it, where it went down and where it is, the part it went down on and the part under it now, whether it went down since the owner last drew, whether it is still down, whether it ended as a tap, whether it was cancelled, such as by a drag that scrolls the area around the owner, the gesture of the arena that the owner won with it, such as a claim or a long press, whether it rested for the time of a long press on the owner since the owner last drew, how many quick presses in one place it ends, and how long the swipe took that it ended as, in seconds.
    struct Press {
        PointerEvent::Device device = PointerEvent::Device::Mouse;
        std::uint64_t id = 0;
        input::MouseButton button = input::MouseButton::Left;
        math::Vec2 start;
        math::Vec2 position;
        double startTime = 0.0;

        // The moment that the system took the press, in seconds of `platform::InputClock`.
        double inputTime = 0.0;
        std::uint32_t part = 0;
        std::uint32_t over = 0;
        bool began = true;
        bool down = true;
        bool tapped = false;
        bool cancelled = false;
        std::optional<GestureArena::Gesture> won{};

        // Where the travel of a drag that the owner won counts from: the slop past the place where the pointer went down, toward where it went as the owner won it, so what the drag moves neither jumps by the slop nor stands still as the pointer turns back.
        math::Vec2 origin{};

        // How far from its position the drag finds the pointer in this frame, as `VelocityTracker::findDragOffset` tells.
        math::Vec2 dragOffset{};
        bool rested = false;
        int clicks = 1;
        std::optional<float> swiped{};

        // Whether the pointer presses as a finger does, as a finger and a pen that scrolls the areas do.
        bool fingerLike = false;

        // Whether the press went down inside an area that scrolls, which may still take it.
        bool inScroll = false;

        // The mean speed of a press that went down and ended between two frames, in UI units per second, which the pointer of the UI tells only some frames later.
        std::optional<math::Vec2> flick{};

        // Whether the pointer holds the owner, also in the first frame of a press that ended before the owner drew it.
        [[nodiscard]] bool isHeld() const noexcept {
            return (down || began) && !cancelled;
        }
        [[nodiscard]] math::Vec2 getDragTravel() const noexcept {
            return position + dragOffset - origin;
        }
        [[nodiscard]] bool isFrom(const PointerEvent& event) const noexcept {
            return device == event.device && id == event.id;
        }
    };

    // How a part shows its press: whether it looks pressed now, and after how many seconds that changes by itself.
    struct Look {
        bool pressed = false;
        std::optional<double> change{};
    };

    // The seconds that a finger rests on a part inside an area that scrolls before the part looks pressed, since a finger that starts to scroll presses nothing, and the seconds that a part looks pressed after a tap that ended before that.
    static constexpr double kPressDelay = 0.1;
    static constexpr double kTapLook = 0.064;

    // Takes an event of a pointer that the GUI layer hands the owner with the part of the owner under the pointer. A press that ends with an up that nothing cancelled is a tap, unless the owner won it with another gesture, such as a long press, a claim or a scroll. A press that goes down while another one holds the owner leaves the first one in place, so a second finger on the same control never takes it over, and a second finger becomes the partner of the first, which a pinch reads.
    void apply(const PointerEvent& event, std::uint32_t part = 0) noexcept;

    // Records that the owner won the arena of the pointer of its press with a gesture, and for a pinch the arenas of both fingers.
    void win(GestureArena::Gesture gesture) noexcept;

    // Records where the travel of the drag of the press counts from.
    void setDragOrigin(math::Vec2 origin) noexcept;

    // Takes how far from its position the drag of the press finds the pointer in this frame, until the next event of the pointer.
    void setDragOffset(math::Vec2 offset) noexcept;

    // Records that the press of the owner ends as a swipe that took a time in seconds.
    void swipe(float seconds) noexcept;

    // Records that the press of the owner rested for the time of a long press.
    void rest() noexcept;

    // Whether the mouse or a pen hovers the owner, from the hover path of the GUI layer.
    [[nodiscard]] bool isHovered() const noexcept {
        return hoverCount > 0;
    }

    // Whether the pointer of the frame, the mouse, a pen or the first finger down, lies over the owner where the person saw it, which the GUI layer finds at the start of each frame.
    [[nodiscard]] bool isOver() const noexcept {
        return over;
    }
    void setOver(bool value) noexcept {
        over = value;
    }

    // The part that the mouse or a pen hovers, or 0, which the GUI layer sets for the innermost node it hovers.
    [[nodiscard]] std::uint32_t getHoveredPart() const noexcept {
        return hoveredPart;
    }
    void setHoveredPart(std::uint32_t part) noexcept {
        hoveredPart = part;
    }

    [[nodiscard]] const std::optional<Press>& getPress() const noexcept {
        return press;
    }

    // The second finger down while the first one holds the owner.
    [[nodiscard]] const std::optional<Press>& getPartner() const noexcept {
        return partner;
    }

    // Whether two fingers pinch the owner: both hold it and the owner won them with a pinch.
    [[nodiscard]] bool isPinched() const noexcept {
        return press && partner && press->isHeld() && partner->isHeld() && partner->won == GestureArena::Gesture::Pinch;
    }

    // Whether the owner scrolls along an axis with the finger that holds it, which the arena gave it.
    [[nodiscard]] bool hasWonScroll(bool horizontal) const noexcept {
        return press && press->isHeld() && press->won == (horizontal ? GestureArena::Gesture::ScrollHorizontal : GestureArena::Gesture::ScrollVertical);
    }

    // Whether a press holds the owner, and the press of a pointer while it does.
    [[nodiscard]] bool isPressed() const noexcept {
        return press && press->isHeld();
    }

    // How the press of a part looks at a time of the UI, in seconds. The press itself never waits, so a tap ends it at once.
    [[nodiscard]] Look getLook(std::uint32_t part, double now) const noexcept;

    // Ends the frame of the owner once it drew: the presses no longer count as new, a press that ended or was cancelled leaves, and the partner of a first finger that lifted becomes the press.
    void settle() noexcept;

    // Cancels the presses and leaves the hover, such as once the app disables the owner.
    void cancelPresses() noexcept;

    // Forgets every pointer, such as when the owner stops drawing.
    void clear() noexcept;

  private:
    [[nodiscard]] Press* findPress(const PointerEvent& event) noexcept;

    std::optional<Press> press;
    std::optional<Press> partner;

    // The part that a short tap pressed and the time of the UI at which it stops looking pressed.
    std::optional<std::uint32_t> tappedPart;
    double tapLookEnd = 0.0;
    int hoverCount = 0;
    std::uint32_t hoveredPart = 0;
    bool over = false;
};

} // namespace haylen::ui
