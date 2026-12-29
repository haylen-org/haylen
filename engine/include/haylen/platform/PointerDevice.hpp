// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `f2eef8273268a99e97b53b2e3cc4807a0d7a96ab90b08c66fe216f6e353b6c61`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::platform {
// What a pointer is.
enum class PointerDevice : std::uint32_t {
    Mouse,
    Touch,
    Pen,
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::PointerDevice> : EnumTable<haylen::platform::PointerDevice> {
    static constexpr std::array<Entry, 3> kNames{{{"mouse", Value::Mouse}, {"touch", Value::Touch}, {"pen", Value::Pen}}};
};

} // namespace haylen::core
