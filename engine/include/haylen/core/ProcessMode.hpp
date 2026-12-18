// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `c0bcae979209fc3a8aac84a13a9e63883304c1dbac8c5598b72a06f229de1835`.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumNames.hpp"

namespace haylen::core {
// How something behaves while the engine is paused. Scenes, autoloads, timers, tweens and sounds each have one. The mode `inherit` takes the mode of the parent, such as the scene below on the stack or the scene that owns a tween, and resolves to `pausable` at the root.
enum class ProcessMode : std::uint32_t {
    Inherit,
    Pausable,
    WhenPaused,
    Always,
    Disabled,
};

template <> struct EnumNames<haylen::core::ProcessMode> {
    using Value = haylen::core::ProcessMode;

    static constexpr std::array<std::pair<std::string_view, Value>, 5> kNames{{{"inherit", Value::Inherit}, {"pausable", Value::Pausable}, {"whenPaused", Value::WhenPaused}, {"always", Value::Always}, {"disabled", Value::Disabled}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
