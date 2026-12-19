#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"

namespace haylen::nodes3d {

// What a listener of one node hears. The listener receives the node itself, except for `ChildAdded` and `ChildRemoved`, which hand it the child that joined or left. A child leaves by a new parent or by its destruction, and `EnabledChanged` fires whenever the node turns on or off in the hierarchy, by its own flag, the flag of an ancestor or a new parent.
enum class NodeEvent3D : std::uint8_t {
    Destroyed,
    ParentChanged,
    ChildAdded,
    ChildRemoved,
    EnabledChanged,
};

} // namespace haylen::nodes3d

namespace haylen::core {

template <> struct EnumNames<haylen::nodes3d::NodeEvent3D> : EnumTable<haylen::nodes3d::NodeEvent3D> {
    static constexpr std::array<Entry, 5> kNames{{{"destroyed", Value::Destroyed}, {"parentChanged", Value::ParentChanged}, {"childAdded", Value::ChildAdded}, {"childRemoved", Value::ChildRemoved}, {"enabledChanged", Value::EnabledChanged}}};
};

} // namespace haylen::core
