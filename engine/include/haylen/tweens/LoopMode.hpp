// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `15834f72ab66204a4571418cf20e3a4f4baf590bddc7947d24574d1d58678b9d`.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumNames.hpp"

namespace haylen::tweens {
// How a tween plays its repeats.
enum class LoopMode : std::uint32_t {
    Restart,
    Yoyo,
    Incremental,
};

} // namespace haylen::tweens

namespace haylen::core {

template <> struct EnumNames<haylen::tweens::LoopMode> {
    using Value = haylen::tweens::LoopMode;

    static constexpr std::array<std::pair<std::string_view, Value>, 3> kNames{{{"restart", Value::Restart}, {"yoyo", Value::Yoyo}, {"incremental", Value::Incremental}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
