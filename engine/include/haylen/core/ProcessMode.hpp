// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `a2ab29fe22f875057a662871e80e14972394f88e2c0718bdbb99706d914ac3b1`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::core {
// How something behaves while the engine is paused. Scenes, autoloads, timers, tweens and sounds each have one. The mode `inherit` takes the mode of the parent, such as the scene below on the stack or the scene that owns a tween, and resolves to `pausable` at the root.
enum class ProcessMode : std::uint32_t {
    Inherit,
    Pausable,
    WhenPaused,
    Always,
    Disabled,
};

template <> struct EnumNames<haylen::core::ProcessMode> : EnumTable<haylen::core::ProcessMode> {
    static constexpr std::array<Entry, 5> kNames{{{"inherit", Value::Inherit}, {"pausable", Value::Pausable}, {"whenPaused", Value::WhenPaused}, {"always", Value::Always}, {"disabled", Value::Disabled}}};
};

} // namespace haylen::core
