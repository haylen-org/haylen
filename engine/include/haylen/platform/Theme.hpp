#pragma once

#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::platform {

// Whether the system shows light or dark colors, which the user may change while the app runs.
enum class Theme : std::uint8_t {
    Light,
    Dark,
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::Theme> : EnumTable<haylen::platform::Theme> {
    static constexpr std::array<Entry, 2> kNames{{{"light", Value::Light}, {"dark", Value::Dark}}};
};

} // namespace haylen::core
