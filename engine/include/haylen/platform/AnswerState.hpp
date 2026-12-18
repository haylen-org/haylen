// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `b5d2a8325e94ceed7bb35a373ea2845d790312db4b710211f4cd4a7b26641ddc`.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumNames.hpp"

namespace haylen::platform {
// How the system answered a call that it may refuse.
enum class AnswerState : std::uint32_t {
    Granted,
    Prompt,
    Denied,
    Unsupported,
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::AnswerState> {
    using Value = haylen::platform::AnswerState;

    static constexpr std::array<std::pair<std::string_view, Value>, 4> kNames{{{"granted", Value::Granted}, {"prompt", Value::Prompt}, {"denied", Value::Denied}, {"unsupported", Value::Unsupported}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
