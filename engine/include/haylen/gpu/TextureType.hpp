// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `da6d8b6b7992314dd9a95ee80aaf8e462d399b04b8eec71bd0316c6140678c36`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// The types of textures.
enum class TextureType : std::uint32_t {
    Flat,
    Array,
    Volume,
    Cube,
    CubeArray,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::TextureType> : EnumTable<haylen::gpu::TextureType> {
    static constexpr std::array<Entry, 5> kNames{{{"flat", Value::Flat}, {"array", Value::Array}, {"volume", Value::Volume}, {"cube", Value::Cube}, {"cubeArray", Value::CubeArray}}};
};

} // namespace haylen::core
