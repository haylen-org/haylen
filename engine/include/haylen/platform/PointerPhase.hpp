// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `782f9170a3acc3abfff662b8f131afbda07d4d23a2caa7baebcc396fb386033e`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::platform {
// What a pointer did over the UI or over the node of a native view.
enum class PointerPhase : std::uint32_t {
    Down,
    Move,
    Up,
    Cancel,
    Wheel,
    Enter,
    Leave,
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::PointerPhase> : EnumTable<haylen::platform::PointerPhase> {
    static constexpr std::array<Entry, 7> kNames{{{"down", Value::Down}, {"move", Value::Move}, {"up", Value::Up}, {"cancel", Value::Cancel}, {"wheel", Value::Wheel}, {"enter", Value::Enter}, {"leave", Value::Leave}}};
};

} // namespace haylen::core
