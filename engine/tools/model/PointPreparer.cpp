#include "model/PointPreparer.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

#include "3d/gltf/FormatNames3D.hpp"
#include "3d/gltf/Quantizer3D.hpp"
#include "3d/graphics/GltfMeshReader3D.hpp"
#include "3d/graphics/PointOctree3D.hpp"
#include "model/AccessorWriter.hpp"

namespace haylen::tools::model {

std::vector<PointPreparer::Cloud> PointPreparer::prepare(GltfRepacker& repacker, const gltf::GltfDocument3D& document, std::uint64_t fewest) {
    std::vector<Cloud> clouds;
    for (std::size_t mesh = 0; mesh < document.meshes.size(); ++mesh) {
        const std::vector<gltf::GltfMesh3D::Primitive>& primitives = document.meshes[mesh].primitives;
        for (std::size_t primitive = 0; primitive < primitives.size(); ++primitive) {
            if (!splits(document, primitives[primitive], fewest)) {
                continue;
            }

            Cloud cloud = split(repacker, document, primitives[primitive], repacker.getJson()["meshes"][mesh]["primitives"][primitive]);
            cloud.mesh = mesh;
            clouds.push_back(cloud);
            repacker.replacePrimitive(mesh, primitive);
        }
    }

    if (!clouds.empty()) {
        GltfRepacker::markExtension(repacker.getJson(), gltf::FormatNames3D::kPointOctree, false);
    }

    return clouds;
}

bool PointPreparer::splits(const gltf::GltfDocument3D& document, const gltf::GltfMesh3D::Primitive& primitive, std::uint64_t fewest) {
    if (primitive.mode != gltf::GltfMesh3D::Primitive::Mode::Points || primitive.gaussianSplatting || primitive.octree || !primitive.targets.empty() || primitive.findAttribute("JOINTS_0")) {
        return false;
    }

    const std::optional<std::size_t> positions = primitive.findAttribute("POSITION");
    return positions && document.accessors[primitive.indices.value_or(*positions)].count > fewest;
}

PointPreparer::Cloud PointPreparer::split(GltfRepacker& repacker, const gltf::GltfDocument3D& document, const gltf::GltfMesh3D::Primitive& primitive, core::Json& written) {
    const std::vector<math::Vec3> positions = graphics3d::GltfMeshReader3D::readVec3(document, *primitive.findAttribute("POSITION"));
    std::vector<std::uint32_t> vertices = graphics3d::GltfMeshReader3D::readCorners(document, primitive, positions.size());
    std::vector<math::Vec3> points(vertices.size());
    std::ranges::transform(vertices, points.begin(), [&positions](std::uint32_t vertex) { return positions[vertex]; });

    const graphics3d::PointOctree3D::Build build = graphics3d::PointOctree3D::build(points);
    std::vector<std::uint32_t> ordered(build.order.size());
    std::vector<math::Vec3> moved(build.order.size());
    for (std::size_t point = 0; point < ordered.size(); ++point) {
        ordered[point] = vertices[build.order[point]];
        moved[point] = points[build.order[point]];
    }

    // Positions take floats with the bounds of the points that stay.
    core::Json attributes = core::Json::object();
    attributes["POSITION"] = repacker.add(AccessorWriter::writeFloats(AccessorWriter::asFloats(moved), gltf::GltfAccessor3D::Type::Vec3, moved.size(), true, GltfRepacker::Use::Points));
    for (const gltf::GltfMesh3D::Attribute& attribute : primitive.attributes) {
        if (attribute.name != "POSITION") {
            attributes[attribute.name] = repacker.add(shrink(attribute, reorder(repacker.readAccessor(attribute.accessor, GltfRepacker::Use::Points), ordered)));
        }
    }

    if (primitive.findAttribute("NORMAL")) {
        GltfRepacker::markExtension(repacker.getJson(), gltf::Quantizer3D::kExtension, true);
    }

    const graphics3d::PointOctree3D::Node& root = build.octree.getNodes().front();
    written["attributes"] = std::move(attributes);
    written.erase("indices");
    written["extensions"][gltf::FormatNames3D::kPointOctree] = {{"bufferView", repacker.addResource(build.octree.write())}, {"corner", {root.corner.x, root.corner.y, root.corner.z}}, {"size", root.size}};
    written["extensions"].erase("KHR_draco_mesh_compression");
    return {.mesh = 0, .pointsBefore = vertices.size(), .points = ordered.size(), .nodes = build.octree.getNodes().size()};
}

GltfRepacker::Data PointPreparer::reorder(GltfRepacker::Data data, std::span<const std::uint32_t> vertices) {
    const std::size_t size = data.bytes.size() / data.count;
    std::vector<std::uint8_t> bytes(vertices.size() * size);
    for (std::size_t point = 0; point < vertices.size(); ++point) {
        std::memcpy(bytes.data() + point * size, data.bytes.data() + vertices[point] * size, size);
    }

    data.bytes = std::move(bytes);
    data.count = vertices.size();
    data.min.clear();
    data.max.clear();
    return data;
}

// Floats of normals and of colors that lie between 0 and 1 take fewer bits, and every other attribute keeps the numbers that it stores.
GltfRepacker::Data PointPreparer::shrink(const gltf::GltfMesh3D::Attribute& attribute, GltfRepacker::Data data) {
    using Component = gltf::GltfAccessor3D::ComponentType;
    if (data.componentType != Component::Float || (attribute.name != "NORMAL" && attribute.name != "COLOR_0")) {
        return data;
    }

    std::vector<float> values(data.bytes.size() / sizeof(float));
    std::memcpy(values.data(), data.bytes.data(), data.bytes.size());
    if (attribute.name == "NORMAL") {
        return AccessorWriter::writeNormalized(values, data.type, data.count, Component::Byte, data.use);
    }

    return gltf::Quantizer3D::isUnitRange(values) ? AccessorWriter::writeNormalized(values, data.type, data.count, Component::UnsignedShort, data.use) : data;
}

} // namespace haylen::tools::model
