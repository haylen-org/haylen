// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `45cf7a91d9ce4acc7bcbde7fa9eba3dec937626a092f27acf7f10c94b4928000`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::ai {
// How a stamp of an influence map weakens from its center to its radius.
enum class Falloff : std::uint32_t {
    Constant,
    Linear,
    Quadratic,
};

} // namespace haylen::ai

namespace haylen::core {

template <> struct EnumNames<haylen::ai::Falloff> : EnumTable<haylen::ai::Falloff> {
    static constexpr std::array<Entry, 3> kNames{{{"constant", Value::Constant}, {"linear", Value::Linear}, {"quadratic", Value::Quadratic}}};
};

} // namespace haylen::core
