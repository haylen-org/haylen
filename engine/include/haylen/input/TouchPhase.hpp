#pragma once

#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::input {

enum class TouchPhase : std::uint8_t {
    Began,
    Moved,
    Stationary,
    Ended,
    Cancelled,
};

} // namespace haylen::input

namespace haylen::core {

template <> struct EnumNames<input::TouchPhase> : EnumTable<input::TouchPhase> {
    static constexpr std::array<Entry, 5> kNames{{{"began", Value::Began}, {"moved", Value::Moved}, {"stationary", Value::Stationary}, {"ended", Value::Ended}, {"cancelled", Value::Cancelled}}};
};

} // namespace haylen::core
