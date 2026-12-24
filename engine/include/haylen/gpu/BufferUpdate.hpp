// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `f2f03ef751fd1bca7d9d2209d0502a92391b5ad2d94a63061ee94aefff8f627a`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// How the contents of a buffer change.
enum class BufferUpdate : std::uint32_t {
    Immutable,
    Dynamic,
    Stream,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::BufferUpdate> : EnumTable<haylen::gpu::BufferUpdate> {
    static constexpr std::array<Entry, 3> kNames{{{"immutable", Value::Immutable}, {"dynamic", Value::Dynamic}, {"stream", Value::Stream}}};
};

} // namespace haylen::core
