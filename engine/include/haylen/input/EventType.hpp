// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `10e7f9697617a565f55684a61e43c868666c0d8c1bb2a70e4efca5b302854c51`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::input {
// The kind of an input of the player that a filter receives.
enum class EventType : std::uint32_t {
    KeyDown,
    KeyUp,
    Character,
    MouseDown,
    MouseUp,
    MouseMove,
    MouseScroll,
    MouseEnter,
    MouseLeave,
    TouchBegan,
    TouchMoved,
    TouchEnded,
    TouchCancelled,
    Rotary,
};

} // namespace haylen::input

namespace haylen::core {

template <> struct EnumNames<haylen::input::EventType> : EnumTable<haylen::input::EventType> {
    static constexpr std::array<Entry, 14> kNames{{{"keyDown", Value::KeyDown}, {"keyUp", Value::KeyUp}, {"character", Value::Character}, {"mouseDown", Value::MouseDown}, {"mouseUp", Value::MouseUp}, {"mouseMove", Value::MouseMove}, {"mouseScroll", Value::MouseScroll}, {"mouseEnter", Value::MouseEnter}, {"mouseLeave", Value::MouseLeave}, {"touchBegan", Value::TouchBegan}, {"touchMoved", Value::TouchMoved}, {"touchEnded", Value::TouchEnded}, {"touchCancelled", Value::TouchCancelled}, {"rotary", Value::Rotary}}};
};

} // namespace haylen::core
