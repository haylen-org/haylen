#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"

namespace haylen::graphics {

// What the handles of a transform gizmo do to its target: move it, rotate it or scale it. A gizmo shows the handles of one mode at a time, and the handles that a plugin adds show in every mode unless they choose otherwise.
enum class GizmoMode : std::uint8_t {
    Move,
    Rotate,
    Scale,
};

} // namespace haylen::graphics

namespace haylen::core {

template <> struct EnumNames<haylen::graphics::GizmoMode> : EnumTable<haylen::graphics::GizmoMode> {
    static constexpr std::array<Entry, 3> kNames{{{"move", Value::Move}, {"rotate", Value::Rotate}, {"scale", Value::Scale}}};
};

} // namespace haylen::core
