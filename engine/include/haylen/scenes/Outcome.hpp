// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `b4db3f5fe2a0394db88953df65349995416ed0f9b77ceef41774a84fac84e805`.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumNames.hpp"

namespace haylen::scenes {
// How a change of the stack ended.
enum class Outcome : std::uint32_t {
    Completed,
    Dropped,
    Failed,
};

} // namespace haylen::scenes

namespace haylen::core {

template <> struct EnumNames<haylen::scenes::Outcome> {
    using Value = haylen::scenes::Outcome;

    static constexpr std::array<std::pair<std::string_view, Value>, 3> kNames{{{"completed", Value::Completed}, {"dropped", Value::Dropped}, {"failed", Value::Failed}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
