#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::nodes {

// What a pointer does over the nodes of a tree, for the components `pointer2d` and `pointer3d` alike. The mouse, a pen that hovers and an aim enter, move and leave. Every press ends with a release and every drag and pinch that started ends, also one that is cancelled. A click is a press and a release on the same component without a move past the slop between them.
enum class PointerKind : std::uint8_t {
    Enter,
    Move,
    Leave,
    Press,
    Release,
    Click,
    LongPress,
    DragStart,
    Drag,
    DragEnd,
    PinchStart,
    Pinch,
    PinchEnd,
};

} // namespace haylen::nodes

namespace haylen::core {

template <> struct EnumNames<haylen::nodes::PointerKind> : EnumTable<haylen::nodes::PointerKind> {
    static constexpr std::array<Entry, 13> kNames{{
        {"enter", Value::Enter},
        {"move", Value::Move},
        {"leave", Value::Leave},
        {"press", Value::Press},
        {"release", Value::Release},
        {"click", Value::Click},
        {"longPress", Value::LongPress},
        {"dragStart", Value::DragStart},
        {"drag", Value::Drag},
        {"dragEnd", Value::DragEnd},
        {"pinchStart", Value::PinchStart},
        {"pinch", Value::Pinch},
        {"pinchEnd", Value::PinchEnd},
    }};
};

} // namespace haylen::core
