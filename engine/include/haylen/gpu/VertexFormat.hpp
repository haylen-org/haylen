// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `be898196866412ec84d90a93d0ea32ecaed302af98e6b31ceb0d144aabda0864`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// The formats of vertex attributes. The normalized and float formats feed float inputs of the shader, from 0 to 1 for an unsigned one and from -1 to 1 for a signed one, and `uByte4`, `short2`, `uShort4` and `uInt` feed integer inputs.
enum class VertexFormat : std::uint32_t {
    Float,
    Float2,
    Float3,
    Float4,
    Half2,
    Half4,
    UByte4,
    UByte4Normalized,
    Byte4Normalized,
    Short2,
    Short2Normalized,
    UShort2Normalized,
    Short4Normalized,
    UShort4,
    UShort4Normalized,
    UInt,
    UInt1010102Normalized,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::VertexFormat> : EnumTable<haylen::gpu::VertexFormat> {
    static constexpr std::array<Entry, 17> kNames{{{"float", Value::Float}, {"float2", Value::Float2}, {"float3", Value::Float3}, {"float4", Value::Float4}, {"half2", Value::Half2}, {"half4", Value::Half4}, {"uByte4", Value::UByte4}, {"uByte4Normalized", Value::UByte4Normalized}, {"byte4Normalized", Value::Byte4Normalized}, {"short2", Value::Short2}, {"short2Normalized", Value::Short2Normalized}, {"uShort2Normalized", Value::UShort2Normalized}, {"short4Normalized", Value::Short4Normalized}, {"uShort4", Value::UShort4}, {"uShort4Normalized", Value::UShort4Normalized}, {"uInt", Value::UInt}, {"uInt1010102Normalized", Value::UInt1010102Normalized}}};
};

} // namespace haylen::core
