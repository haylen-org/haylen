#pragma once

#include <cstddef>
#include <optional>
#include <string>

#include "haylen/core/Json.hpp"

namespace haylen::gltf {

// An image with the sampler that reads it. A texture without a sampler repeats and lets the renderer choose its filters, and a texture without a source takes its image from an extension.
struct Texture {
    // The image that the texture shows: the KTX2 image of `KHR_texture_basisu`, which reaches the GPU compressed, else the WebP image of `EXT_texture_webp`, else its source, which is the fallback of both, or none for a texture that names no image that Haylen reads.
    [[nodiscard]] std::optional<std::size_t> getImage() const;

    std::string name;
    std::optional<std::size_t> sampler;
    std::optional<std::size_t> source;
    core::Json extras;
    core::Json extensions;
};

} // namespace haylen::gltf
