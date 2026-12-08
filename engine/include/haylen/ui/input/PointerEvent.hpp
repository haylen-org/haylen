#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumNames.hpp"
#include "haylen/input/KeyModifiers.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"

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

    // The real time of the UI when the event arrived, in seconds.
    double time = 0.0;

    // A wheel scrolls by steps and a precise device, such as a trackpad, by points of the screen, with positive values for scrolling up and to the left, in the phase of its gesture.
    math::Vec2 scroll{};
    bool preciseScroll = false;
    platform::Event::ScrollPhase scrollPhase = platform::Event::ScrollPhase::None;

    // A pen reports how hard it presses from 0 to 1, how far it leans from upright along the x and y axes of the screen and how far it turns about its own axis, both in radians, and whether it hovers above the screen without touching it. The mouse and fingers leave them at rest.
    float pressure = 0.0F;
    math::Vec2 tilt{};
    float rotation = 0.0F;
    bool hovering = false;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::PointerEvent::Device> {
    using Value = haylen::ui::PointerEvent::Device;
    static constexpr std::array<std::pair<std::string_view, Value>, 3> kNames{{
        {"mouse", Value::Mouse},
        {"touch", Value::Touch},
        {"pen", Value::Pen},
    }};
    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
