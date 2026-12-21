// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `39c7c08d9812ea260b7510f83e5673fb4913d41a0ef135b7ee27de221565a6d8`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::ai {
// What changed for a target of a perception.
enum class PerceptionChange : std::uint32_t {
    Perceived,
    Lost,
    Forgotten,
};

} // namespace haylen::ai

namespace haylen::core {

template <> struct EnumNames<haylen::ai::PerceptionChange> : EnumTable<haylen::ai::PerceptionChange> {
    static constexpr std::array<Entry, 3> kNames{{{"perceived", Value::Perceived}, {"lost", Value::Lost}, {"forgotten", Value::Forgotten}}};
};

} // namespace haylen::core
