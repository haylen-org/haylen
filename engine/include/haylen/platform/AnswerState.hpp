// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `9917b3e98d0fb8f14151bd472a5f0a6d7849655c409b665fc83f56b400b8c7d0`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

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

template <> struct EnumNames<haylen::platform::AnswerState> : EnumTable<haylen::platform::AnswerState> {
    static constexpr std::array<Entry, 4> kNames{{{"granted", Value::Granted}, {"prompt", Value::Prompt}, {"denied", Value::Denied}, {"unsupported", Value::Unsupported}}};
};

} // namespace haylen::core
