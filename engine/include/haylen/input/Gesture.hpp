#pragma once

#include <array>
#include <cstddef>
#include <string_view>

#include "haylen/math/Vec2.hpp"

namespace haylen::input {

// A recognized gesture in design coordinates, whose type names it in the words of its recognizer, such as `tap`. A swipe carries its movement in `delta`, and a pinch carries its center, the movement of the center in `delta`, its scale and its rotation in radians since exactly two fingers touched the screen.
struct Gesture {
    static constexpr std::string_view kTap = "tap";
    static constexpr std::string_view kDoubleTap = "doubleTap";
    static constexpr std::string_view kLongPress = "longPress";
    static constexpr std::string_view kSwipe = "swipe";
    static constexpr std::string_view kPinch = "pinch";

    // The types of the gestures of `GestureRecognizer`.
    static constexpr std::array<std::string_view, 5> kBuiltInTypes{kTap, kDoubleTap, kLongPress, kSwipe, kPinch};

    // The gestures of one frame that the lists of gestures keep room for from the start, a tap and a double tap of four fingers, so the first tap of an app allocates nothing in its frame.
    static constexpr std::size_t kFrameRoom = 8;

    std::string_view type = kTap;
    math::Vec2 position;
    math::Vec2 delta{};
    float scale = 1.0F;
    float rotation = 0.0F;
};

} // namespace haylen::input
