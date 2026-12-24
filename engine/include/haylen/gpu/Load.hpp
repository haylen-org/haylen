// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `a815d7480f484c8c9c2d55292c35e586ba6cac684385b66464eccc69fd13a4bd`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// What a pass starts an attachment with.
enum class Load : std::uint32_t {
    Clear,
    Keep,
    DontCare,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::Load> : EnumTable<haylen::gpu::Load> {
    static constexpr std::array<Entry, 3> kNames{{{"clear", Value::Clear}, {"keep", Value::Keep}, {"dontCare", Value::DontCare}}};
};

} // namespace haylen::core
