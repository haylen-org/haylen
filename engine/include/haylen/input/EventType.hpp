// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `fc053de58187b59b245a8ce3b7c23c5ce3e75e4efb8c250c56d863ef58c1b4cf`.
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
};

} // namespace haylen::input

namespace haylen::core {

template <> struct EnumNames<haylen::input::EventType> : EnumTable<haylen::input::EventType> {
    static constexpr std::array<Entry, 13> kNames{{{"keyDown", Value::KeyDown}, {"keyUp", Value::KeyUp}, {"character", Value::Character}, {"mouseDown", Value::MouseDown}, {"mouseUp", Value::MouseUp}, {"mouseMove", Value::MouseMove}, {"mouseScroll", Value::MouseScroll}, {"mouseEnter", Value::MouseEnter}, {"mouseLeave", Value::MouseLeave}, {"touchBegan", Value::TouchBegan}, {"touchMoved", Value::TouchMoved}, {"touchEnded", Value::TouchEnded}, {"touchCancelled", Value::TouchCancelled}}};
};

} // namespace haylen::core
