// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `d0c67bc0bb030c5d6b1c5f03389b31c2f54797ed0bedb3f36cc1a41025cd444d`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// The stages of programs.
enum class Stage : std::uint32_t {
    Vertex,
    Fragment,
    Compute,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::Stage> : EnumTable<haylen::gpu::Stage> {
    static constexpr std::array<Entry, 3> kNames{{{"vertex", Value::Vertex}, {"fragment", Value::Fragment}, {"compute", Value::Compute}}};
};

} // namespace haylen::core
