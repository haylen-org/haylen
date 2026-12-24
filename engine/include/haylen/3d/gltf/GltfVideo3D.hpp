#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "haylen/3d/gltf/GltfBuffer3D.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::gltf {

// A video of `KHR_texture_video` that textures play, held encoded as the file stores it, in a buffer view, a file beside the document or a `data:` URI. A video in a file beside the document stays there, since it streams from the package while it plays.
struct GltfVideo3D {
    std::string name;
    GltfBuffer3D::Storage storage = GltfBuffer3D::Storage::BufferView;
    std::optional<std::size_t> bufferView;

    // The URI as the file writes it and the path of the video in the content folder of the package, for a video in a file beside the document.
    std::string uri;
    std::string path;

    // The media type with its codecs as the file names it, such as `video/webm;codecs=vp9`, or empty for a file beside the document without one.
    std::string mimeType;

    // The encoded bytes of a video in a `data:` URI, which the reader loaded. A video in a buffer view reads its bytes from its buffer.
    std::vector<std::uint8_t> data;
    core::Json extras;
    core::Json extensions;
};

} // namespace haylen::gltf
