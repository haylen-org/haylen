// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `3295a1e82b6e39e95980aad120027f42ebf2c26ed290ea9473120a8bbe662e77`.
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
    Sparse,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::ImageKind> : EnumTable<haylen::gpu::ImageKind> {
    static constexpr std::array<Entry, 7> kNames{{{"texture", Value::Texture}, {"dynamic", Value::Dynamic}, {"renderTarget", Value::RenderTarget}, {"depthStencil", Value::DepthStencil}, {"storage", Value::Storage}, {"shadingRate", Value::ShadingRate}, {"sparse", Value::Sparse}}};
};

} // namespace haylen::core
