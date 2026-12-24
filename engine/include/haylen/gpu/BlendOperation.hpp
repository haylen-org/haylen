// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `6f4f071a351512cbdeb4a35e106914e2e45bdeef31906fb2d78aeff38fa2875d`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// How a blend joins the color of the draw, the source, and the color under it, the destination.
enum class BlendOperation : std::uint32_t {
    Add,
    Subtract,
    ReverseSubtract,
    Minimum,
    Maximum,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::BlendOperation> : EnumTable<haylen::gpu::BlendOperation> {
    static constexpr std::array<Entry, 5> kNames{{{"add", Value::Add}, {"subtract", Value::Subtract}, {"reverseSubtract", Value::ReverseSubtract}, {"minimum", Value::Minimum}, {"maximum", Value::Maximum}}};
};

} // namespace haylen::core
