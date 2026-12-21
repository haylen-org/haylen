// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `0c2664005933366145b10f38e35330684bed2367c45aa9725dbaeae6d6eae96e`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::debug {
// The kind of the canvas or view that a debug drawing draws into, which a drawer reads to draw only where it belongs, such as the shapes of a world never on the screen.
enum class DrawingDestination : std::uint32_t {
    World,
    Screen,
    Target,
    View,
};

} // namespace haylen::debug

namespace haylen::core {

template <> struct EnumNames<haylen::debug::DrawingDestination> : EnumTable<haylen::debug::DrawingDestination> {
    static constexpr std::array<Entry, 4> kNames{{{"world", Value::World}, {"screen", Value::Screen}, {"target", Value::Target}, {"view", Value::View}}};
};

} // namespace haylen::core
