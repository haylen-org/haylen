// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `12a166d7f2a070959ef8bc0cc3ad40d139abe36aeda0ac4cd3d3ec92212a35e3`.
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
    AfterTransforms,
};

} // namespace haylen::nodes

namespace haylen::core {

template <> struct EnumNames<haylen::nodes::Phase> : EnumTable<haylen::nodes::Phase> {
    static constexpr std::array<Entry, 4> kNames{{{"fixedUpdate", Value::FixedUpdate}, {"update", Value::Update}, {"lateUpdate", Value::LateUpdate}, {"afterTransforms", Value::AfterTransforms}}};
};

} // namespace haylen::core
