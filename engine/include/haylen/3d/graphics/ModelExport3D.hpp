#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"

namespace haylen::graphics3d {

// How `Graphics3DPlugin::encodeModel` writes nodes of 3D into the bytes of a GLB file, which this engine and the programs that read glTF 2.0 open.
struct ModelExport3D {
    // The files that hold the images of the materials inside the GLB file. PNG keeps every pixel. JPEG takes less room for photos and keeps PNG for an image with alpha and for the images of baked light. KTX2 keeps the pixels with their mip levels, which this engine reads and few other programs do, since they are not in the formats of Basis Universal that `KHR_texture_basisu` names.
    enum class Images : std::uint8_t {
        Png,
        Jpeg,
        Ktx2,
    };

    // How the vertices, the triangles and the keys lie in the file. Meshopt compresses them with the codecs of meshoptimizer of `KHR_meshopt_compression`, which keep every number and which the file then requires. Draco compresses the vertices and the triangles of each mesh much further by the extension `KHR_draco_mesh_compression`, which the file then requires, and keeps floats in fewer bits, which the plugin `haylen.gltf.draco` does in an app that adds it.
    enum class Compression : std::uint8_t {
        None,
        Meshopt,
        Draco,
    };

    // Receives the bytes of the file, or the reason it could not be written.
    using Callback = std::function<void(std::optional<std::vector<std::uint8_t>> file, const std::string& error)>;

    Images images = Images::Png;

    // The quality of JPEG images, from 1 to `graphics::Image::kBestJpegQuality`, and `graphics::Image::kDefaultJpegQuality` without a value. No other format takes it.
    std::optional<int> quality{};

    // Whether the file holds the clips of the animators among the nodes.
    bool animations = true;

    // Whether the vertices keep normals and tangents in bytes, which the file then requires `KHR_mesh_quantization` for, texture coordinates and colors from 0 to 1 in 16 bits, and weights in bytes. Positions keep their floats.
    bool quantize = false;
    Compression compress = Compression::None;

    // Throws `std::invalid_argument` for a quality out of its range or of images that take none.
    void check() const;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::ModelExport3D::Images> : EnumTable<haylen::graphics3d::ModelExport3D::Images> {
    static constexpr std::array<Entry, 3> kNames{{{"png", Value::Png}, {"jpeg", Value::Jpeg}, {"ktx2", Value::Ktx2}}};
};

template <> struct EnumNames<haylen::graphics3d::ModelExport3D::Compression> : EnumTable<haylen::graphics3d::ModelExport3D::Compression> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"meshopt", Value::Meshopt}, {"draco", Value::Draco}}};
};

} // namespace haylen::core
