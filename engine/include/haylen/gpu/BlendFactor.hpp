// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `bb2c8b18b30f3426064255d379b536c36cca654d5112670ec0fbc93c3ec55ebf`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// What a blend multiplies a color by.
enum class BlendFactor : std::uint32_t {
    Zero,
    One,
    SourceColor,
    OneMinusSourceColor,
    SourceAlpha,
    OneMinusSourceAlpha,
    DestinationColor,
    OneMinusDestinationColor,
    DestinationAlpha,
    OneMinusDestinationAlpha,
    SourceAlphaSaturated,
    BlendColor,
    OneMinusBlendColor,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::BlendFactor> : EnumTable<haylen::gpu::BlendFactor> {
    static constexpr std::array<Entry, 13> kNames{{{"zero", Value::Zero}, {"one", Value::One}, {"sourceColor", Value::SourceColor}, {"oneMinusSourceColor", Value::OneMinusSourceColor}, {"sourceAlpha", Value::SourceAlpha}, {"oneMinusSourceAlpha", Value::OneMinusSourceAlpha}, {"destinationColor", Value::DestinationColor}, {"oneMinusDestinationColor", Value::OneMinusDestinationColor}, {"destinationAlpha", Value::DestinationAlpha}, {"oneMinusDestinationAlpha", Value::OneMinusDestinationAlpha}, {"sourceAlphaSaturated", Value::SourceAlphaSaturated}, {"blendColor", Value::BlendColor}, {"oneMinusBlendColor", Value::OneMinusBlendColor}}};
};

} // namespace haylen::core
