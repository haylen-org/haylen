// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `db01f08787753f0fc24f905b568786c42c74f2ca2144e254ff7cd4c645334aee`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::ai {
// The sense that perceived a target.
enum class Sense : std::uint32_t {
    Sight,
    Hearing,
    Touch,
};

} // namespace haylen::ai

namespace haylen::core {

template <> struct EnumNames<haylen::ai::Sense> : EnumTable<haylen::ai::Sense> {
    static constexpr std::array<Entry, 3> kNames{{{"sight", Value::Sight}, {"hearing", Value::Hearing}, {"touch", Value::Touch}}};
};

} // namespace haylen::core
