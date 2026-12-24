// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `4fada46da3a1fc12acff0a66817cdb984cd8c5684df4ebe6bfe532b874f4136d`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// What the vertices of a draw form.
enum class Primitive : std::uint32_t {
    Triangles,
    TriangleStrip,
    Lines,
    LineStrip,
    Points,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::Primitive> : EnumTable<haylen::gpu::Primitive> {
    static constexpr std::array<Entry, 5> kNames{{{"triangles", Value::Triangles}, {"triangleStrip", Value::TriangleStrip}, {"lines", Value::Lines}, {"lineStrip", Value::LineStrip}, {"points", Value::Points}}};
};

} // namespace haylen::core
