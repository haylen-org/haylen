#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "haylen/3d/gltf/GltfBuffer3D.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::io {
class PackageReader;
}

namespace haylen::gltf {

// An image that textures sample, held encoded as the file stores it, in a buffer view, a file beside the document or a `data:` URI, and decoded only when it is asked for.
struct GltfImage3D {
    // Where the encoded bytes of an image lie in a file that the reader left them in, the GLB file or a file beside the document.
    struct Place {
        std::shared_ptr<io::PackageReader> file{};
        std::uint64_t offset = 0;
        std::uint64_t length = 0;
    };

    std::string name;
    GltfBuffer3D::Storage storage = GltfBuffer3D::Storage::BufferView;
    std::optional<std::size_t> bufferView;

    // The URI as the file writes it and the path of the image in the content folder of the package, for an image in a file beside the document.
    std::string uri;
    std::string path;

    // The media type of the encoded bytes, such as `image/png`, as the file names it or as the signature of the bytes tells.
    std::string mimeType;

    // The encoded bytes of an image in a file or a `data:` URI, which the reader loaded. An image in a buffer view reads its bytes from its buffer.
    std::vector<std::uint8_t> data;

    // The place of a KTX2 image that `GltfReader3D::InPlace::images` leaves in its file, whose bytes the document then does not hold.
    std::optional<Place> place;
    core::Json extras;
    core::Json extensions;
};

} // namespace haylen::gltf
