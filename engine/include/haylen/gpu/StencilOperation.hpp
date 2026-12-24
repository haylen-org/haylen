// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `d3e387190d8fade60669cd10793ea8d0b0ea12cd06ab04801d5e9717072bcfd3`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// What a draw does with the stencil under it.
enum class StencilOperation : std::uint32_t {
    Keep,
    Zero,
    Replace,
    IncrementClamp,
    DecrementClamp,
    Invert,
    IncrementWrap,
    DecrementWrap,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::StencilOperation> : EnumTable<haylen::gpu::StencilOperation> {
    static constexpr std::array<Entry, 8> kNames{{{"keep", Value::Keep}, {"zero", Value::Zero}, {"replace", Value::Replace}, {"incrementClamp", Value::IncrementClamp}, {"decrementClamp", Value::DecrementClamp}, {"invert", Value::Invert}, {"incrementWrap", Value::IncrementWrap}, {"decrementWrap", Value::DecrementWrap}}};
};

} // namespace haylen::core
