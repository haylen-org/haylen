// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `9ebd1655b1f6188a6979fc1e7618b7ce221a8fb388eb70767089e280d0ab0a93`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::ai {
// What a node of a behavior tree answers when it ticks.
enum class BehaviorStatus : std::uint32_t {
    Success,
    Failure,
    Running,
};

} // namespace haylen::ai

namespace haylen::core {

template <> struct EnumNames<haylen::ai::BehaviorStatus> : EnumTable<haylen::ai::BehaviorStatus> {
    static constexpr std::array<Entry, 3> kNames{{{"success", Value::Success}, {"failure", Value::Failure}, {"running", Value::Running}}};
};

} // namespace haylen::core
