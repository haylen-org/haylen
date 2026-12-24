// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `8a64eec13b51adfda9d857596679a0e25c88c0f832a7ddb7ac33e6f946adad5b`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// The order of the vertices of a front face on the screen.
enum class FrontFace : std::uint32_t {
    CounterClockwise,
    Clockwise,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::FrontFace> : EnumTable<haylen::gpu::FrontFace> {
    static constexpr std::array<Entry, 2> kNames{{{"counterClockwise", Value::CounterClockwise}, {"clockwise", Value::Clockwise}}};
};

} // namespace haylen::core
