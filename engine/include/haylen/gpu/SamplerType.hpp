// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `29812f055c7bbd8c54828ecff8c7f1d3013dd9a3ce2285a3988c1f58a6c59402`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// What a sampler slot of a program does.
enum class SamplerType : std::uint32_t {
    Filtering,
    NonFiltering,
    Comparison,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::SamplerType> : EnumTable<haylen::gpu::SamplerType> {
    static constexpr std::array<Entry, 3> kNames{{{"filtering", Value::Filtering}, {"nonFiltering", Value::NonFiltering}, {"comparison", Value::Comparison}}};
};

} // namespace haylen::core
