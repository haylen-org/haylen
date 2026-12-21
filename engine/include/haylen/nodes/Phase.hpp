// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `c67f3b735ccb32f2e157811cafa58d480471735752cf1cb4b0f13e441ed2ccd1`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::nodes {
// The phases of the frame that the nodes plugin runs the components in.
enum class Phase : std::uint32_t {
    FixedUpdate,
    Update,
    LateUpdate,
};

} // namespace haylen::nodes

namespace haylen::core {

template <> struct EnumNames<haylen::nodes::Phase> : EnumTable<haylen::nodes::Phase> {
    static constexpr std::array<Entry, 3> kNames{{{"fixedUpdate", Value::FixedUpdate}, {"update", Value::Update}, {"lateUpdate", Value::LateUpdate}}};
};

} // namespace haylen::core
