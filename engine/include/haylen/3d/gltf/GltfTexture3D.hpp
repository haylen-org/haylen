#pragma once

#include <cstddef>
#include <optional>
#include <string>

#include "haylen/core/Json.hpp"

namespace haylen::gltf {

// An image with the sampler that reads it. A texture without a sampler repeats and lets the renderer choose its filters, and a texture without a source takes its image from an extension.
struct GltfTexture3D {
    // The image that the texture shows: the KTX2 image of `KHR_texture_basisu`, which reaches the GPU compressed, else the WebP image of `EXT_texture_webp`, else its source, which is the fallback of both, or none for a texture that names no image that Haylen reads.
    [[nodiscard]] std::optional<std::size_t> getImage() const;

    // The video of `KHR_texture_video` that the texture plays in place of its image, which every use of the texture shares: its place in `GltfDocument3D::videos`, the time in seconds that it starts at, whether it plays as soon as it is ready and whether it starts again once it ends.
    struct VideoSource {
        std::size_t source = 0;
        float playhead = 0.0F;
        bool autoplay = false;
        bool loop = false;
    };

    std::string name;
    std::optional<std::size_t> sampler;
    std::optional<std::size_t> source;
    std::optional<VideoSource> video;
    core::Json extras;
    core::Json extensions;
};

} // namespace haylen::gltf
