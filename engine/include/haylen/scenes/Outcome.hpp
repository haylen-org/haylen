// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `c36cee62753b785ec33a2e2b2a7beecaa22374f823db7d552cd586d774cccf4c`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::scenes {
// How a change of the stack ended.
enum class Outcome : std::uint32_t {
    Completed,
    Dropped,
    Failed,
};

} // namespace haylen::scenes

namespace haylen::core {

template <> struct EnumNames<haylen::scenes::Outcome> : EnumTable<haylen::scenes::Outcome> {
    static constexpr std::array<Entry, 3> kNames{{{"completed", Value::Completed}, {"dropped", Value::Dropped}, {"failed", Value::Failed}}};
};

} // namespace haylen::core
