// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `56f635e3f873fbc02a3a4111d2383977d0f870f5c30c6056ad129e10b62d5c18`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// What a pass leaves of an attachment, which tile GPUs skip writing back to memory when the pass discards it.
enum class Store : std::uint32_t {
    Store,
    Discard,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::Store> : EnumTable<haylen::gpu::Store> {
    static constexpr std::array<Entry, 2> kNames{{{"store", Value::Store}, {"discard", Value::Discard}}};
};

} // namespace haylen::core
