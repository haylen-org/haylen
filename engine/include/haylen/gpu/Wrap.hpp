// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `835c49ecf31463935da17afcecd454f28649e465f7933df4d9d2e7e86dedb248`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// How a sampler reads coordinates outside the image.
enum class Wrap : std::uint32_t {
    ClampToEdge,
    Repeat,
    MirroredRepeat,
    ClampToBorder,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::Wrap> : EnumTable<haylen::gpu::Wrap> {
    static constexpr std::array<Entry, 4> kNames{{{"clampToEdge", Value::ClampToEdge}, {"repeat", Value::Repeat}, {"mirroredRepeat", Value::MirroredRepeat}, {"clampToBorder", Value::ClampToBorder}}};
};

} // namespace haylen::core
