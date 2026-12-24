// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `5382625a35148144fd78d011b585d181a8d4c820b865f4b5b45ae99c0978c8ce`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::nodes {
// How a build of a prefab over frames ended.
enum class BuildOutcome : std::uint32_t {
    Completed,
    Cancelled,
    Failed,
};

} // namespace haylen::nodes

namespace haylen::core {

template <> struct EnumNames<haylen::nodes::BuildOutcome> : EnumTable<haylen::nodes::BuildOutcome> {
    static constexpr std::array<Entry, 3> kNames{{{"completed", Value::Completed}, {"cancelled", Value::Cancelled}, {"failed", Value::Failed}}};
};

} // namespace haylen::core
