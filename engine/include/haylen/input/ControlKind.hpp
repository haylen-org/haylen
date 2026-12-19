// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `a12eb82378678ecc5da63d736b099d279069007f7d01e5179dc190cb27007f7a`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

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

template <> struct EnumNames<haylen::input::ControlKind> : EnumTable<haylen::input::ControlKind> {
    static constexpr std::array<Entry, 4> kNames{{{"button", Value::Button}, {"axis", Value::Axis}, {"vector2", Value::Vector2}, {"vector3", Value::Vector3}}};
};

} // namespace haylen::core
