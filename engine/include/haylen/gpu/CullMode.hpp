// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `b3455d06b9ea6f48dba4e7097382a14ff8173b891b07f0372f6e56c560953df3`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// The faces that a pipeline leaves out.
enum class CullMode : std::uint32_t {
    None,
    Front,
    Back,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::CullMode> : EnumTable<haylen::gpu::CullMode> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"front", Value::Front}, {"back", Value::Back}}};
};

} // namespace haylen::core
