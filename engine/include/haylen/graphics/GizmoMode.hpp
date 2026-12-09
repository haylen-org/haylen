#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumNames.hpp"

namespace haylen::graphics {

// What the handles of a transform gizmo do to its target: move it, rotate it or scale it. A gizmo shows the handles of one mode at a time, and the handles that a plugin adds show in every mode unless they choose otherwise.
enum class GizmoMode : std::uint8_t {
    Move,
    Rotate,
    Scale,
};

} // namespace haylen::graphics

namespace haylen::core {

template <> struct EnumNames<haylen::graphics::GizmoMode> {
    using Value = haylen::graphics::GizmoMode;

    static constexpr std::array<std::pair<std::string_view, Value>, 3> kNames{{{"move", Value::Move}, {"rotate", Value::Rotate}, {"scale", Value::Scale}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
