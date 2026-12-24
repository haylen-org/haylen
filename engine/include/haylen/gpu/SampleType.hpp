// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `81587de86876a33d0f0b9bc15ce0bc8a8110271ff9517674a69f665fcd1d8d8e`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// What a texture slot of a program reads.
enum class SampleType : std::uint32_t {
    Float,
    UnfilterableFloat,
    Depth,
    SignedInteger,
    UnsignedInteger,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::SampleType> : EnumTable<haylen::gpu::SampleType> {
    static constexpr std::array<Entry, 5> kNames{{{"float", Value::Float}, {"unfilterableFloat", Value::UnfilterableFloat}, {"depth", Value::Depth}, {"signedInteger", Value::SignedInteger}, {"unsignedInteger", Value::UnsignedInteger}}};
};

} // namespace haylen::core
