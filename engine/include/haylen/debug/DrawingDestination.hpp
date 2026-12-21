// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `d5aa6102eee0f5716589f77f124cedc544fc4fc97135e91757c6e5c761591e2a`.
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
};

} // namespace haylen::debug

namespace haylen::core {

template <> struct EnumNames<haylen::debug::DrawingDestination> : EnumTable<haylen::debug::DrawingDestination> {
    static constexpr std::array<Entry, 3> kNames{{{"world", Value::World}, {"screen", Value::Screen}, {"target", Value::Target}}};
};

} // namespace haylen::core
