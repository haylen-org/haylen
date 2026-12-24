#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "3d/graphics/GltfStrokes3D.hpp"
#include "3d/graphics/PointCloudSource3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfMesh3D.hpp"

namespace haylen::gltf {
class PointSource3D;
}

namespace haylen::graphics3d {

// The points of a primitive of a glTF file with an octree, which stay in the file until a view needs the points of a node, in the colors that the lines and points of a model draw in.
class GltfPointSource3D final : public PointCloudSource3D {
  public:
    GltfPointSource3D(PointOctree3D cloudOctree, bool normals, std::shared_ptr<const gltf::PointSource3D> pointSource, GltfStrokes3D::Shade materialShade, std::string sourceFile);

    [[nodiscard]] std::string_view getFile() const noexcept override {
        return file;
    }
    void read(const PointOctree3D::Node& node, std::span<std::uint8_t> into) const override;
    [[nodiscard]] bool isWaiting(std::uint64_t offset) const noexcept override;

    // Packs the points of nodes that follow one another from a primitive that holds the points of these nodes alone.
    static void pack(const gltf::GltfDocument3D& document, const gltf::GltfMesh3D::Primitive& primitive, const GltfStrokes3D::Shade& shade, std::span<const PointOctree3D::Node> nodes, std::span<std::uint8_t> into);

  private:
    std::shared_ptr<const gltf::PointSource3D> source;
    GltfStrokes3D::Shade shade;
    std::string file;
};

} // namespace haylen::graphics3d
