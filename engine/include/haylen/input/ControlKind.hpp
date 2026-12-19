// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `dfb43271694e2e6137308617fc7400028a97ea99c80dbeee8e01051384992189`.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumNames.hpp"

namespace haylen::input {
// What a control of a device reports, which says how many numbers of its value it uses.
enum class ControlKind : std::uint32_t {
    Button,
    Axis,
    Vector2,
    Vector3,
};

} // namespace haylen::input

namespace haylen::core {

template <> struct EnumNames<haylen::input::ControlKind> {
    using Value = haylen::input::ControlKind;

    static constexpr std::array<std::pair<std::string_view, Value>, 4> kNames{{{"button", Value::Button}, {"axis", Value::Axis}, {"vector2", Value::Vector2}, {"vector3", Value::Vector3}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
