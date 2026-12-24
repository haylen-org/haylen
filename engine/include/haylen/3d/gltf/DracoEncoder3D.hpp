#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfMesh3D.hpp"

namespace haylen::gltf {

// Compresses the triangles of a primitive into the data of the extension `KHR_draco_mesh_compression`, which `GltfReader3D` decodes. The plugin `haylen.gltf.draco` provides it to an app that names the plugin in the `engine.add` of its `haylen.json`, and the export of 3D models writes its files through it.
class DracoEncoder3D {
  public:
    static constexpr std::string_view kService = "haylen.gltf.DracoEncoder";

    // The data, which names each attribute by its place in the list of the primitive, and the counts of vertices and indices that it decodes into, which the accessors of the primitive then hold.
    struct Encoded {
        std::vector<std::uint8_t> bytes;
        std::uint64_t vertexCount = 0;
        std::uint64_t indexCount = 0;
    };

    DracoEncoder3D() = default;
    virtual ~DracoEncoder3D() = default;
    DracoEncoder3D(const DracoEncoder3D&) = delete;
    DracoEncoder3D& operator=(const DracoEncoder3D&) = delete;

    // Any thread calls it. The vertices keep their order where the primitive has morph targets, whose differences follow it, and otherwise take the order that compresses best. Throws `std::runtime_error` for triangles that do not compress.
    [[nodiscard]] virtual Encoded encode(const GltfDocument3D& document, const GltfMesh3D::Primitive& primitive) const = 0;
};

} // namespace haylen::gltf
