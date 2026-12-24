#include "3d/physics/GltfGeometry3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <numeric>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "haylen/3d/gltf/AccessorReader3D.hpp"
#include "haylen/math/Mat3.hpp"

namespace haylen::physics3d {

GltfGeometry3D::Source GltfGeometry3D::ofNode(const gltf::GltfDocument3D& document, std::size_t node) {
    if (node >= document.nodes.size()) {
        throw std::invalid_argument(std::format("The glTF file \"{}\" has no node {}.", document.file, node));
    }

    const gltf::GltfNode3D& owner = document.nodes[node];
    if (!owner.mesh) {
        throw std::invalid_argument(std::format("The node {} of the glTF file \"{}\" has no mesh to make a collision shape of.", node, document.file));
    }

    const std::vector<float>& weights = owner.weights.empty() ? document.meshes[*owner.mesh].weights : owner.weights;
    return {.mesh = *owner.mesh, .weights = weights, .scale = placeInFile(document, node).transform.scale, .subject = std::format("mesh of the node {}", node)};
}

// Each target moves the positions by its weight, and the scale sizes them after.
std::vector<math::Vec3> GltfGeometry3D::readPositions(const gltf::GltfDocument3D& document, const Source& source, const gltf::GltfMesh3D::Primitive& primitive) {
    const std::optional<std::size_t> accessor = primitive.findAttribute("POSITION");
    if (!accessor) {
        return {};
    }

    const std::vector<float> values = gltf::AccessorReader3D::readFloats(document, *accessor);
    std::vector<math::Vec3> positions(values.size() / 3);
    for (std::size_t vertex = 0; vertex < positions.size(); ++vertex) {
        positions[vertex] = {values[vertex * 3], values[vertex * 3 + 1], values[vertex * 3 + 2]};
    }

    for (std::size_t target = 0; target < primitive.targets.size() && target < source.weights.size(); ++target) {
        const auto moved = std::ranges::find(primitive.targets[target], std::string_view("POSITION"), &gltf::GltfMesh3D::Attribute::name);
        if (source.weights[target] == 0.0F || moved == primitive.targets[target].end()) {
            continue;
        }

        const std::vector<float> offsets = gltf::AccessorReader3D::readFloats(document, moved->accessor);
        for (std::size_t vertex = 0; vertex < positions.size(); ++vertex) {
            positions[vertex] += math::Vec3{offsets[vertex * 3], offsets[vertex * 3 + 1], offsets[vertex * 3 + 2]} * source.weights[target];
        }
    }

    for (math::Vec3& position : positions) {
        position = {position.x * source.scale.x, position.y * source.scale.y, position.z * source.scale.z};
    }

    return positions;
}

GltfGeometry3D::Placement GltfGeometry3D::place(const Placement& parent, const gltf::GltfNode3D& node) {
    const math::Transform3D local{.position = node.translation, .rotation = node.rotation.getNormalized(), .scale = node.scale};
    Placement placement{.matrix = parent.matrix * node.getLocalMatrix(), .transform = (parent.transform * local).foldMirrors()};
    const math::Mat3 linear = placement.matrix.getLinear();
    math::Vec3& scale = placement.transform.scale;
    scale = {std::copysign(linear.getColumn(0).getLength(), scale.x), std::copysign(linear.getColumn(1).getLength(), scale.y), std::copysign(linear.getColumn(2).getLength(), scale.z)};
    placement.transform.position = placement.matrix.getTranslation();
    return placement;
}

GltfGeometry3D::Placement GltfGeometry3D::placeInFile(const gltf::GltfDocument3D& document, std::size_t node) {
    const std::optional<std::size_t> parent = document.nodes[node].parent;
    return place(parent ? placeInFile(document, *parent) : Placement{}, document.nodes[node]);
}

// Strips and fans turn into lists of triangles that keep the winding of their first triangle.
void GltfGeometry3D::appendTriangles(const gltf::GltfMesh3D::Primitive& primitive, const std::vector<std::uint32_t>& order, std::uint32_t base, std::vector<std::uint32_t>& indices) {
    using Mode = gltf::GltfMesh3D::Primitive::Mode;
    const std::size_t step = primitive.mode == Mode::Triangles ? 3 : 1;
    for (std::size_t corner = 0; corner + 2 < order.size(); corner += step) {
        std::array<std::uint32_t, 3> triangle{order[corner], order[corner + 1], order[corner + 2]};
        if (primitive.mode == Mode::TriangleFan) {
            triangle = {order[0], order[corner + 1], order[corner + 2]};
        } else if (primitive.mode == Mode::TriangleStrip && corner % 2 == 1) {
            triangle = {order[corner + 1], order[corner], order[corner + 2]};
        }

        for (const std::uint32_t vertex : triangle) {
            indices.push_back(base + vertex);
        }
    }
}

GltfGeometry3D::Surface GltfGeometry3D::readTriangles(const gltf::GltfDocument3D& document, const Source& source) {
    using Mode = gltf::GltfMesh3D::Primitive::Mode;
    Surface surface;
    for (const gltf::GltfMesh3D::Primitive& primitive : document.meshes[source.mesh].primitives) {
        if (primitive.mode != Mode::Triangles && primitive.mode != Mode::TriangleStrip && primitive.mode != Mode::TriangleFan) {
            continue;
        }

        const std::vector<math::Vec3> positions = readPositions(document, source, primitive);
        std::vector<std::uint32_t> order;
        if (primitive.indices) {
            order = gltf::AccessorReader3D::readUnsigned(document, *primitive.indices);
        } else {
            order.resize(positions.size());
            std::iota(order.begin(), order.end(), std::uint32_t{0});
        }

        const auto base = static_cast<std::uint32_t>(surface.positions.size());
        surface.positions.insert(surface.positions.end(), positions.begin(), positions.end());
        appendTriangles(primitive, order, base, surface.indices);
    }

    if (surface.indices.empty()) {
        throw std::invalid_argument(std::format("The {} of the glTF file \"{}\" draws no triangles, so it makes no triangle mesh. Make a convex hull of it instead.", source.subject, document.file));
    }

    if (source.scale.x * source.scale.y * source.scale.z < 0.0F) {
        for (std::size_t corner = 0; corner < surface.indices.size(); corner += 3) {
            std::swap(surface.indices[corner + 1], surface.indices[corner + 2]);
        }
    }

    return surface;
}

std::vector<math::Vec3> GltfGeometry3D::readPoints(const gltf::GltfDocument3D& document, const Source& source) {
    std::vector<math::Vec3> points;
    for (const gltf::GltfMesh3D::Primitive& primitive : document.meshes[source.mesh].primitives) {
        const std::vector<math::Vec3> positions = readPositions(document, source, primitive);
        points.insert(points.end(), positions.begin(), positions.end());
    }

    return points;
}

} // namespace haylen::physics3d
