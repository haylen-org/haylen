#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::gltf {

// The bytes of geometry, animation and images that buffer views divide, read from the binary chunk of a GLB file, a file beside a `.gltf` file or a `data:` URI.
struct GltfBuffer3D {
    // Where the bytes of a buffer or an image come from.
    enum class Storage : std::uint8_t {
        Glb,
        File,
        DataUri,
        BufferView,
        // Bytes that the reader decodes from compressed data of the file: a fallback buffer of compressed streams, which holds only what its buffer views decode into, and the buffer after the buffers of the file that holds the meshes that Draco decoded.
        Decoded,
        // Bytes that the reader of an extension of the app or of a plugin unpacked and added after the buffers of the file.
        Extension,
    };

    std::string name;
    Storage storage = Storage::Glb;

    // The URI as the file writes it and the path of the file in the content folder of the package, for a buffer in a file beside the document.
    std::string uri;
    std::string path;

    std::uint64_t byteLength = 0;

    // The first `byteLength` bytes of the resource, which the reader loaded.
    std::vector<std::uint8_t> data;
    core::Json extras;
    core::Json extensions;
};

} // namespace haylen::gltf

namespace haylen::core {

template <> struct EnumNames<haylen::gltf::GltfBuffer3D::Storage> : EnumTable<haylen::gltf::GltfBuffer3D::Storage> {
    static constexpr std::array<Entry, 6> kNames{{{"glb", Value::Glb}, {"file", Value::File}, {"dataUri", Value::DataUri}, {"bufferView", Value::BufferView}, {"decoded", Value::Decoded}, {"extension", Value::Extension}}};
};

} // namespace haylen::core
