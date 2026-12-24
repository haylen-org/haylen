// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `44dbc264b8ff89c043def1cc876660c490f839be233124d02bf1e6ee07998051`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// What an image serves as.
enum class ImageKind : std::uint32_t {
    Texture,
    Dynamic,
    RenderTarget,
    DepthStencil,
    Storage,
    ShadingRate,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::ImageKind> : EnumTable<haylen::gpu::ImageKind> {
    static constexpr std::array<Entry, 6> kNames{{{"texture", Value::Texture}, {"dynamic", Value::Dynamic}, {"renderTarget", Value::RenderTarget}, {"depthStencil", Value::DepthStencil}, {"storage", Value::Storage}, {"shadingRate", Value::ShadingRate}}};
};

} // namespace haylen::core
