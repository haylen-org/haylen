#include "3d/graphics/GltfStrokes3D.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <utility>
#include <vector>

#include "3d/graphics/GltfMeshReader3D.hpp"
#include "haylen/3d/gltf/GltfReadError3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Pairs of points and loops alone keep the form that joins them, while a mesh that mixes them takes a line for each pair and brings each loop back to its first point.
GltfStrokes3D::Result GltfStrokes3D::read(const gltf::GltfDocument3D& document, std::size_t mesh, bool skinned, std::span<const ModelData3D::Material> materials) {
    using Mode = gltf::GltfMesh3D::Primitive::Mode;
    Result result;
    std::vector<const gltf::GltfMesh3D::Primitive*> primitives;
    for (const gltf::GltfMesh3D::Primitive& primitive : document.meshes.at(mesh).primitives) {
        if (!draws(primitive)) {
            continue;
        }

        if (skinned || !primitive.targets.empty()) {
            ++result.skipped;
            continue;
        }

        if (!primitive.findAttribute("POSITION")) {
            throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::MissingProperty, std::format("A primitive of mesh {} of the glTF file \"{}\" has no positions, so it draws nothing. Export the model again from the tool that made it, so it follows glTF 2.0.", mesh, document.file));
        }

        primitives.push_back(&primitive);
    }

    const auto holdsOnly = [&primitives](Mode mode) { return std::ranges::all_of(primitives, [mode](const gltf::GltfMesh3D::Primitive* primitive) { return primitive->mode == Mode::Points || primitive->mode == mode; }); };
    LineData3D lines;
    PointData3D points;
    lines.segments = holdsOnly(Mode::Lines);
    lines.closed = !lines.segments && holdsOnly(Mode::LineLoop);
    for (const gltf::GltfMesh3D::Primitive* primitive : primitives) {
        if (primitive->mode == Mode::Points) {
            append(document, *primitive, materials, points);
        } else {
            append(document, *primitive, !lines.closed, materials, lines);
        }
    }

    if (!lines.points.empty()) {
        result.lines = std::make_shared<const LineData3D>(std::move(lines));
    }

    if (!points.points.empty()) {
        result.points = std::make_shared<const PointData3D>(std::move(points));
    }

    return result;
}

std::size_t GltfStrokes3D::count(const gltf::GltfDocument3D& document, std::size_t mesh) {
    return static_cast<std::size_t>(std::ranges::count_if(document.meshes.at(mesh).primitives, draws));
}

bool GltfStrokes3D::draws(const gltf::GltfMesh3D::Primitive& primitive) noexcept {
    return !primitive.gaussianSplatting && !primitive.octree && !GltfMeshReader3D::drawsTriangles(primitive.mode);
}

void GltfStrokes3D::append(const gltf::GltfDocument3D& document, const gltf::GltfMesh3D::Primitive& primitive, bool repeatsLoops, std::span<const ModelData3D::Material> materials, LineData3D& lines) {
    using Mode = gltf::GltfMesh3D::Primitive::Mode;
    PointData3D vertices;
    append(document, primitive, materials, vertices);
    if (vertices.points.empty()) {
        return;
    }

    if (primitive.mode == Mode::Lines) {
        vertices.points.resize(vertices.points.size() / 2 * 2);
        vertices.colors.resize(vertices.points.size());
    } else if (primitive.mode == Mode::LineLoop && repeatsLoops) {
        vertices.points.push_back(vertices.points.front());
        vertices.colors.push_back(vertices.colors.front());
    }

    const auto first = static_cast<std::uint32_t>(lines.points.size());
    const auto count = static_cast<std::uint32_t>(vertices.points.size());
    if (!lines.segments) {
        const std::uint32_t step = primitive.mode == Mode::Lines ? 2 : std::max(count, 1U);
        for (std::uint32_t start = 0; start < count; start += step) {
            lines.starts.push_back(first + start);
        }
    }

    lines.points.insert(lines.points.end(), vertices.points.begin(), vertices.points.end());
    lines.colors.insert(lines.colors.end(), vertices.colors.begin(), vertices.colors.end());
}

void GltfStrokes3D::append(const gltf::GltfDocument3D& document, const gltf::GltfMesh3D::Primitive& primitive, std::span<const ModelData3D::Material> materials, PointData3D& points) {
    const std::vector<math::Vec3> positions = GltfMeshReader3D::readVec3(document, *primitive.findAttribute("POSITION"));
    const std::optional<std::size_t> attribute = primitive.findAttribute("COLOR_0");
    const std::vector<math::Color> colors = attribute ? GltfMeshReader3D::readColors(document, *attribute) : std::vector<math::Color>();
    const Shade shade = getShade(primitive, materials);
    for (const std::uint32_t vertex : GltfMeshReader3D::readCorners(document, primitive, positions.size())) {
        points.points.push_back(positions.at(vertex));
        points.colors.push_back(shade.apply(colors.empty() ? math::Color::white() : colors.at(vertex)));
    }
}

GltfStrokes3D::Shade::Shade(const Material3D::Options& material) noexcept : base(material.baseColor.getLinear()), light(material.emissiveColor.getLinear() * material.emissiveStrength), alphaMode(material.alphaMode), alphaCutoff(material.alphaCutoff) {}

math::Color GltfStrokes3D::Shade::apply(const math::Color& vertex) const noexcept {
    float alpha = base.a * vertex.a;
    if (alphaMode == Material3D::AlphaMode::Opaque) {
        alpha = 1.0F;
    } else if (alphaMode == Material3D::AlphaMode::Mask) {
        alpha = alpha >= alphaCutoff ? 1.0F : 0.0F;
    }

    return math::Color::fromLinear({base.r * vertex.r + light.r, base.g * vertex.g + light.g, base.b * vertex.b + light.b, alpha});
}

GltfStrokes3D::Shade GltfStrokes3D::getShade(const gltf::GltfMesh3D::Primitive& primitive, std::span<const ModelData3D::Material> materials) noexcept {
    return primitive.material && *primitive.material < materials.size() ? Shade(materials[*primitive.material].options) : Shade();
}

} // namespace haylen::graphics3d
