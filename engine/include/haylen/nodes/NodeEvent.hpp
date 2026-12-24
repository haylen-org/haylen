// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `62342f16d0ec4a1d7830b1a82dd5bbd72aed34786a93e4e62f4c14b3c841fde1`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::nodes {
// What a listener of one node hears.
enum class NodeEvent : std::uint32_t {
    Destroyed,
    ParentChanged,
    ChildAdded,
    ChildRemoved,
    EnabledChanged,
};

} // namespace haylen::nodes

namespace haylen::core {

template <> struct EnumNames<haylen::nodes::NodeEvent> : EnumTable<haylen::nodes::NodeEvent> {
    static constexpr std::array<Entry, 5> kNames{{{"destroyed", Value::Destroyed}, {"parentChanged", Value::ParentChanged}, {"childAdded", Value::ChildAdded}, {"childRemoved", Value::ChildRemoved}, {"enabledChanged", Value::EnabledChanged}}};
};

} // namespace haylen::core
