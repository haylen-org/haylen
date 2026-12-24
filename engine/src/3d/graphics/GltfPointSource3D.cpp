#include "3d/graphics/GltfPointSource3D.hpp"

#include <cstddef>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include "3d/gltf/PointSource3D.hpp"
#include "3d/graphics/GltfMeshReader3D.hpp"
#include "3d/graphics/PointPacker3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

GltfPointSource3D::GltfPointSource3D(PointOctree3D cloudOctree, bool normals, std::shared_ptr<const gltf::PointSource3D> pointSource, GltfStrokes3D::Shade materialShade, std::string sourceFile) : PointCloudSource3D(std::move(cloudOctree), normals), source(std::move(pointSource)), shade(materialShade), file(std::move(sourceFile)) {}

void GltfPointSource3D::pack(const gltf::GltfDocument3D& document, const gltf::GltfMesh3D::Primitive& primitive, const GltfStrokes3D::Shade& shade, std::span<const PointOctree3D::Node> nodes, std::span<std::uint8_t> into) {
    const std::vector<math::Vec3> points = GltfMeshReader3D::readVec3(document, *primitive.findAttribute("POSITION"));
    const std::optional<std::size_t> normalAttribute = primitive.findAttribute("NORMAL");
    const std::vector<math::Vec3> normals = normalAttribute ? GltfMeshReader3D::readVec3(document, *normalAttribute) : std::vector<math::Vec3>();
    const std::optional<std::size_t> colorAttribute = primitive.findAttribute("COLOR_0");
    std::vector<math::Color> colors = colorAttribute ? GltfMeshReader3D::readColors(document, *colorAttribute) : std::vector<math::Color>(points.size(), math::Color::white());
    for (math::Color& color : colors) {
        color = shade.apply(color);
    }

    // The accessors of a primitive hold as many values as its positions, which a file that breaks the rule of glTF may not.
    const std::size_t count = into.size() / PointPacker3D::kPointBytes;
    if (points.size() < count || colors.size() < count || (!normals.empty() && normals.size() < count)) {
        throw std::runtime_error(std::format("The points of the glTF file \"{}\" hold fewer normals or colors than positions. Export the model again from the tool that made it, so it follows glTF 2.0.", document.file));
    }

    std::size_t first = 0;
    for (const PointOctree3D::Node& node : nodes) {
        const std::span<const math::Vec3> held = normals.empty() ? std::span<const math::Vec3>() : std::span(normals).subspan(first, node.count);
        PointPacker3D::pack(node, std::span(points).subspan(first, node.count), std::span(colors).subspan(first, node.count), held, into.subspan(first * PointPacker3D::kPointBytes, node.count * PointPacker3D::kPointBytes));
        first += node.count;
    }
}

void GltfPointSource3D::read(const PointOctree3D::Node& node, std::span<std::uint8_t> into) const {
    const gltf::GltfDocument3D document = source->read(node.firstPoint, node.count);
    pack(document, document.meshes.front().primitives.front(), shade, std::span(&node, 1), into);
}

bool GltfPointSource3D::isWaiting(std::uint64_t offset) const noexcept {
    return source->isWaiting(offset);
}

} // namespace haylen::graphics3d
