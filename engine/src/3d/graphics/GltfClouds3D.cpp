#include "3d/graphics/GltfClouds3D.hpp"

#include <algorithm>
#include <cstdint>
#include <utility>

#include "3d/graphics/GltfPointSource3D.hpp"
#include "3d/graphics/GltfStrokes3D.hpp"
#include "3d/graphics/MemoryPointSource3D.hpp"
#include "3d/graphics/PointOctree3D.hpp"
#include "3d/graphics/PointPacker3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"

namespace haylen::graphics3d {

GltfClouds3D::Result GltfClouds3D::read(const gltf::GltfDocument3D& document, std::size_t mesh, bool skinned, std::span<const ModelData3D::Material> materials) {
    if (skinned) {
        return {.skipped = count(document, mesh)};
    }

    Result result;
    for (const gltf::GltfMesh3D::Primitive& primitive : document.meshes.at(mesh).primitives) {
        if (primitive.octree) {
            result.clouds.push_back(readCloud(document, primitive, materials));
        }
    }

    return result;
}

std::size_t GltfClouds3D::count(const gltf::GltfDocument3D& document, std::size_t mesh) {
    return static_cast<std::size_t>(std::ranges::count_if(document.meshes.at(mesh).primitives, [](const gltf::GltfMesh3D::Primitive& primitive) { return primitive.octree.has_value(); }));
}

// The points that the document holds, such as those of a compressed file, pack into memory at once.
std::shared_ptr<const PointCloudData3D> GltfClouds3D::readCloud(const gltf::GltfDocument3D& document, const gltf::GltfMesh3D::Primitive& primitive, std::span<const ModelData3D::Material> materials) {
    const gltf::GltfMesh3D::Primitive::PointOctree& stored = *primitive.octree;
    const std::size_t count = static_cast<std::size_t>(document.accessors.at(*primitive.findAttribute("POSITION")).count);
    PointOctree3D octree = PointOctree3D::read(document.getViewBytes(stored.bufferView), count, stored.corner, stored.size, document.file);

    const bool unlit = primitive.material && *primitive.material < materials.size() && materials[*primitive.material].options.model == Material3D::Model::Unlit;
    const bool normals = !unlit && primitive.findAttribute("NORMAL").has_value();
    const GltfStrokes3D::Shade shade = GltfStrokes3D::getShade(primitive, materials);
    if (stored.source) {
        return std::make_shared<const PointCloudData3D>(std::make_unique<const GltfPointSource3D>(std::move(octree), normals, stored.source, shade, document.file));
    }

    std::vector<std::uint8_t> packed(count * PointPacker3D::kPointBytes);
    GltfPointSource3D::pack(document, primitive, shade, octree.getNodes(), packed);
    return std::make_shared<const PointCloudData3D>(std::make_unique<const MemoryPointSource3D>(std::move(octree), normals, std::move(packed)));
}

} // namespace haylen::graphics3d
