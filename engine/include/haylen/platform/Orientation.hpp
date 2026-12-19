#pragma once

#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::platform {

// Orientations of the screen. An app declares the ones it supports in `haylen.json` and can lock them at run time, while the screen itself always reports `Landscape` or `Portrait`.
enum class Orientation : std::uint8_t {
    Landscape,
    Portrait,
    Any,
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::Orientation> : EnumTable<haylen::platform::Orientation> {
    static constexpr std::array<Entry, 3> kNames{{{"landscape", Value::Landscape}, {"portrait", Value::Portrait}, {"any", Value::Any}}};
};

} // namespace haylen::core
