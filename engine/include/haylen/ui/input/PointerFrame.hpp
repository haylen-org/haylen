#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "haylen/input/Controls.hpp"
#include "haylen/input/KeyModifiers.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/input/PressCounter.hpp"
#include "haylen/input/PressSeries.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Pen.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "haylen/ui/input/VelocityTracker.hpp"

namespace haylen::ui {

// The primary pointer of the UI in one frame, in UI units: the mouse or a pen that hovers or draws, or the first finger or pen down that scrolls as a finger until it lifts. The UI backend takes the inputs of each frame from its queue, so a press and its release reach the components in two frames.
class PointerFrame final {
  public:
    static constexpr std::size_t kButtonCount = input::Controls::kMouseButtonCount;

    // One input of the pointer in the order it came: where the pointer stands, which is unset once it leaves, a button that goes down or up, another finger that goes on with the press from where it stands, or a gesture around the pressed node that took the press of the button, such as an area that scrolls.
    struct Input {
        enum class Kind : std::uint8_t {
            Position,
            Button,
            Handover,
            Taken,
        };

        Kind kind = Kind::Position;
        PointerEvent::Device device = PointerEvent::Device::Mouse;
        std::optional<math::Vec2> position{};
        input::MouseButton button = input::MouseButton::Left;
        bool down = false;

        // Whether a button goes up because the system took its press away, such as for a gesture of its own, so nothing that held it lets go.
        bool cancelled = false;

        // The modifier keys that were held as a button changed.
        input::KeyModifiers modifiers{};

        // What a pen reports with the input, whether it hovers above the screen and whether it touches the screen as a precise pointer.
        platform::Pen pen{};
        bool hovering = false;
        bool precise = false;

        // The moment the system took the input, in seconds of `platform::InputClock`, or 0 for an input that no system took, such as the place that the pointer keeps on the screen when the UI moves under it.
        double time = 0.0;
    };

    // A button in the frame: whether it is down, went down or let go in this frame, which a press that the system cancelled never does, where the pointer stood last when it went down, how long it has been down, which is 0 in the frame it went down and negative while it is up, the farthest the pointer travelled from where it went down, squared, in the frame it went down how many quick presses in one place that press ends, which is 0 in the other frames, how many quick presses the last press ended, which stays while it is down and after it lets go, the modifier keys that were held as it went down, which a quick press keeps when they went up in the same frame, and whether the press belongs to nobody anymore, because a gesture around the pressed node took it or the system took it away, which stays until the next press.
    struct Button {
        bool down = false;
        bool began = false;
        bool lifted = false;
        math::Vec2 start{};
        float heldSeconds = -1.0F;
        float travelSquared = 0.0F;
        int clicks = 0;
        int series = 0;
        input::KeyModifiers modifiers{};
        bool cancelled = false;
    };

    // Where the pointer stands, or nothing while it is away. The frame in which a finger lands shows the place where it landed, and the next one where it went since then.
    [[nodiscard]] std::optional<math::Vec2> getPosition() const noexcept {
        return position;
    }

    // Where the pointer stood last, which stays once it leaves, such as the place a press that the lost focus ended reports.
    [[nodiscard]] math::Vec2 getLastPosition() const noexcept {
        return lastPosition;
    }

    // How far the pointer moved in this frame, which is zero in the frame it appears or leaves.
    [[nodiscard]] math::Vec2 getMotion() const noexcept {
        return motion;
    }

    // How far the place of the pointer jumped in this frame because another finger went on with its press, which counts neither as motion nor as travel.
    [[nodiscard]] math::Vec2 getHandover() const noexcept {
        return handover;
    }

    // The device of the latest input of the pointer.
    [[nodiscard]] PointerEvent::Device getDevice() const noexcept {
        return device;
    }

    // Whether the pointer scrolls the areas and presses as a finger does: a finger, or a pen that touches the screen and is not precise.
    [[nodiscard]] bool isFingerLike() const noexcept {
        return PointerEvent::isFingerLike(device, hovering, precise);
    }

    // What the pen reported with the latest input of the pointer, which stays at rest for the mouse and a finger, and whether it hovers above the screen.
    [[nodiscard]] const platform::Pen& getPen() const noexcept {
        return pen;
    }
    [[nodiscard]] bool isHovering() const noexcept {
        return hovering;
    }

    [[nodiscard]] const Button& getButton(input::MouseButton button = input::MouseButton::Left) const noexcept {
        return buttons[static_cast<std::size_t>(button)];
    }
    [[nodiscard]] bool isDown(input::MouseButton button = input::MouseButton::Left) const noexcept {
        return getButton(button).down;
    }
    [[nodiscard]] bool hasBegun(input::MouseButton button = input::MouseButton::Left) const noexcept {
        return getButton(button).began;
    }
    [[nodiscard]] bool hasLifted(input::MouseButton button = input::MouseButton::Left) const noexcept {
        return getButton(button).lifted;
    }
    [[nodiscard]] bool hasAnyBegun() const noexcept;
    [[nodiscard]] bool isAnyDown() const noexcept;

    // The way from where the button went down to the pointer, while the button is down and in the frame it lets go, and zero otherwise.
    [[nodiscard]] math::Vec2 getTravel(input::MouseButton button = input::MouseButton::Left) const noexcept;

    // The travel of the left button to the newest place of the pointer, also in the frame in which a finger landed, which an area that scrolls follows.
    [[nodiscard]] math::Vec2 getLatestTravel() const noexcept;

    // How far from its newest place a drag finds the pointer that holds the left button in a frame that shows at a `refresh`, as `VelocityTracker::findDragOffset` tells.
    [[nodiscard]] math::Vec2 getDragOffset(double refresh) const noexcept;

    // The newest place of the pointer that the frame took, or nothing while it is away.
    [[nodiscard]] std::optional<math::Vec2> getLatestPosition() const noexcept {
        return latest;
    }

    // Whether the button is down and the pointer travelled at least a distance from where it went down since then.
    [[nodiscard]] bool isDragging(input::MouseButton button, float distance) const noexcept;

    // How fast the pointer moved while the left button was down, in UI units per second at the moment of its latest input, from the times that the system gave its samples, so the frame rate never changes it. It is zero once the pointer rested for a pause before that moment, as a finger that stops before it lifts does, and it stays after the button lets go until the next press.
    [[nodiscard]] math::Vec2 getVelocity() const noexcept;

    // The same speed as the scroll views of Apple platforms measure it, which leaves out how a finger brakes as it lifts, as `VelocityTracker::getSettledVelocity` does.
    [[nodiscard]] math::Vec2 getSettledVelocity() const noexcept;

    // The seconds of `platform::InputClock` at which the system let the left button go last, or 0 when it gave that release no time.
    [[nodiscard]] double getLiftTime() const noexcept {
        return liftTime;
    }

    // Takes how close two presses follow each other to count as one series, with distances in UI units.
    void setPressSeries(const input::PressSeries& value) noexcept {
        pressSeries = value;
    }
    [[nodiscard]] const input::PressSeries& getPressSeries() const noexcept {
        return pressSeries;
    }

    // The backend applies the inputs of the frame in their order, clears the pointer when the window lost the focus in the frame, which ends a press without letting it go, and then advances the frame by its time.
    void apply(const Input& input) noexcept;
    void clear() noexcept;
    void advance(float seconds) noexcept;

  private:
    // Ends the press of a button without letting it go.
    static void cancel(Button& button) noexcept;

    input::PressSeries pressSeries;
    std::optional<math::Vec2> latest;
    std::optional<math::Vec2> position;
    std::optional<math::Vec2> previous;
    math::Vec2 lastPosition{};
    math::Vec2 motion{};
    math::Vec2 handover{};
    math::Vec2 pendingHandover{};
    PointerEvent::Device device = PointerEvent::Device::Mouse;
    platform::Pen pen{};
    bool hovering = false;
    bool precise = false;
    std::array<Button, kButtonCount> buttons{};
    std::array<input::PressCounter, kButtonCount> counters{};
    double time = 0.0;
    VelocityTracker tracker;
    double inputTime = 0.0;
    double liftTime = 0.0;
};

} // namespace haylen::ui
