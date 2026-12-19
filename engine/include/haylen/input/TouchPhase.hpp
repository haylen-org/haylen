// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `a4fe38c68ca984b97ae8633ce19d2e7bca4667d480fb965e8c730fe4a77f164a`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::input {
// Where a finger is in its touch.
enum class TouchPhase : std::uint32_t {
    Began,
    Moved,
    Stationary,
    Ended,
    Cancelled,
};

} // namespace haylen::input

namespace haylen::core {

template <> struct EnumNames<haylen::input::TouchPhase> : EnumTable<haylen::input::TouchPhase> {
    static constexpr std::array<Entry, 5> kNames{{{"began", Value::Began}, {"moved", Value::Moved}, {"stationary", Value::Stationary}, {"ended", Value::Ended}, {"cancelled", Value::Cancelled}}};
};

} // namespace haylen::core
