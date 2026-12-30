#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/input/KeyModifiers.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Pen.hpp"

namespace haylen::ui {

// A pointer as the layers of the UI hear it: the mouse, a finger or a pen, with its place in UI units, whose origin is the top left of the visible area. The input router makes one for every pointer that a platform event moves.
struct PointerEvent {
    // A pointer goes down, moves and goes up, or the router takes it away with a cancel once a layer below took its press. A wheel or a trackpad scrolls, and the mouse and a pen enter and leave a layer as they hover.
    enum class Kind : std::uint8_t {
        Down,
        Move,
        Up,
        Cancel,
        Wheel,
        Enter,
        Leave,
    };

    enum class Device : std::uint8_t {
        Mouse,
        Touch,
        Pen,
    };

    // The id of the pointer among those of its device: a finger and a pen keep the id their platform gives them, and the mouse has the id 0.
    std::uint64_t id = 0;
    Kind kind = Kind::Move;
    Device device = Device::Mouse;
    math::Vec2 position{};

    // The place of the pointer in framebuffer pixels, which stays on the same point of the screen when the UI changes its scale.
    math::Vec2 framebufferPosition{};
    input::MouseButton button = input::MouseButton::Left;
    input::KeyModifiers modifiers{};

    // How many quick presses in one place a pointer that goes down ends, 1 for one on its own, which the layer of the GUIs counts and every other event leaves at 0.
    int clicks = 0;

    // The real time of the UI when the event arrived, in seconds.
    double time = 0.0;

    // The moment the system took the input, in seconds of `platform::InputClock`, which the speed of a finger reads. The input router takes it from the platform event, and a pointer that an app hands a surface of the UI without one takes the moment the surface receives it.
    double inputTime = 0.0;

    // Whether the engine placed a finger that moves where it is at the time of the frame, as `platform::Event::resampled` tells, which is no sample of its speed.
    bool resampled = false;

    // A wheel scrolls by steps and a precise device, such as a trackpad, by points of the screen, with positive values for scrolling up and to the left, in the phase of its gesture.
    math::Vec2 scroll{};
    bool preciseScroll = false;
    platform::Event::ScrollPhase scrollPhase = platform::Event::ScrollPhase::None;
    // How far the crown or the bezel of a watch turned, in steps of the device with positive values clockwise, for a wheel that a rotary input turns, which scrolls the area at the center of the window.
    float rotation = 0.0F;

    // What a pen reports besides its place, and whether it hovers above the screen without touching it. The mouse and fingers leave them at rest.
    platform::Pen pen{};
    bool hovering = false;

    // Whether a pen that touches the screen acts as a precise pointer, as the mouse does, because an area under the place it went down turns off the scrolling of pens. The layer of the GUIs sets it on every event of the press.
    bool precise = false;

    // Whether a press as a finger does went down inside an area that scrolls, which may still take it. The layer of the GUIs sets it on the event that goes down.
    bool inScroll = false;

    // Whether the pointer touches the screen, as a finger and a pen that does not hover do, which the app hears as a touch.
    [[nodiscard]] bool isOnScreen() const noexcept {
        return device == Device::Touch || (device == Device::Pen && !hovering);
    }

    // Whether the event ends a press of the button: the button goes up, while another one of the pointer changes nothing, or the pointer is taken away.
    [[nodiscard]] bool endsPress(input::MouseButton pressed) const noexcept {
        return kind == Kind::Cancel || (kind == Kind::Up && button == pressed);
    }

    // Whether the pointer scrolls the areas under it and presses as a finger does: a finger, or a pen that touches the screen and is not precise.
    [[nodiscard]] bool isFingerLike() const noexcept {
        return isFingerLike(device, hovering, precise);
    }
    [[nodiscard]] static bool isFingerLike(Device device, bool hovering, bool precise) noexcept {
        return device == Device::Touch || (device == Device::Pen && !hovering && !precise);
    }
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::PointerEvent::Kind> : EnumTable<haylen::ui::PointerEvent::Kind> {
    static constexpr std::array<Entry, 7> kNames{{
        {"down", Value::Down},
        {"move", Value::Move},
        {"up", Value::Up},
        {"cancel", Value::Cancel},
        {"wheel", Value::Wheel},
        {"enter", Value::Enter},
        {"leave", Value::Leave},
    }};
};

template <> struct EnumNames<haylen::ui::PointerEvent::Device> : EnumTable<haylen::ui::PointerEvent::Device> {
    static constexpr std::array<Entry, 3> kNames{{
        {"mouse", Value::Mouse},
        {"touch", Value::Touch},
        {"pen", Value::Pen},
    }};
};

} // namespace haylen::core
