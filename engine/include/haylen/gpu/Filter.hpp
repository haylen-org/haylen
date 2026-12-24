// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `88cbad3a4fef84ec774465357bdadb8ed6994dd4347df1ae35221f8e9e32f457`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// How a sampler reads between texels.
enum class Filter : std::uint32_t {
    Nearest,
    Linear,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::Filter> : EnumTable<haylen::gpu::Filter> {
    static constexpr std::array<Entry, 2> kNames{{{"nearest", Value::Nearest}, {"linear", Value::Linear}}};
};

} // namespace haylen::core
