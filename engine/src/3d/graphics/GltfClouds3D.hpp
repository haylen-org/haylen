#pragma once

#include <cstddef>
#include <memory>
#include <span>
#include <vector>

#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfMesh3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/graphics/PointCloudData3D.hpp"

namespace haylen::graphics3d {

// Reads the primitives of points with an octree of `HAYLEN_point_octree` of a mesh of a glTF document, each one as a cloud of its own, in the colors that `GltfStrokes3D` gives the other points of the mesh. A cloud has normals where the file gives its points normals and the lights shade its material.
class GltfClouds3D final {
  public:
    struct Result {
        std::vector<std::shared_ptr<const PointCloudData3D>> clouds{};

        // The primitives that no cloud draws, since a skin moves their points.
        std::size_t skipped = 0;
    };

    // Throws `std::runtime_error` for an octree that Haylen does not write.
    [[nodiscard]] static Result read(const gltf::GltfDocument3D& document, std::size_t mesh, bool skinned, std::span<const ModelData3D::Material> materials);

    // How many primitives of a mesh hold an octree.
    [[nodiscard]] static std::size_t count(const gltf::GltfDocument3D& document, std::size_t mesh);

  private:
    [[nodiscard]] static std::shared_ptr<const PointCloudData3D> readCloud(const gltf::GltfDocument3D& document, const gltf::GltfMesh3D::Primitive& primitive, std::span<const ModelData3D::Material> materials);
};

} // namespace haylen::graphics3d
