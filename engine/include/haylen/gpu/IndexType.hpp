// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `37964d125528d7e4e5c0f40b64890025648c1a6a230daf51e024da7b68e40c05`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// The type of the indices of a draw.
enum class IndexType : std::uint32_t {
    None,
    Uint16,
    Uint32,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::IndexType> : EnumTable<haylen::gpu::IndexType> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"uint16", Value::Uint16}, {"uint32", Value::Uint32}}};
};

} // namespace haylen::core
