#include "3d/graphics/GltfSplats3D.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <numeric>
#include <stdexcept>
#include <string_view>

#include "haylen/3d/gltf/AccessorReader3D.hpp"
#include "haylen/3d/gltf/GltfReadError3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

std::optional<SplatData3D> GltfSplats3D::read(const gltf::GltfDocument3D& document, std::size_t mesh) {
    const gltf::GltfMesh3D& source = document.meshes.at(mesh);
    std::vector<const gltf::GltfMesh3D::Primitive*> primitives;
    for (const gltf::GltfMesh3D::Primitive& primitive : source.primitives) {
        if (!primitive.gaussianSplatting) {
            continue;
        }

        if (!primitives.empty() && primitives.front()->gaussianSplatting->colorSpace != primitive.gaussianSplatting->colorSpace) {
            throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::InvalidValue, std::format("The gaussian splats of mesh {} of the glTF file \"{}\" lie in two color spaces, which one cloud of a mesh does not draw. Export every primitive of splats of the mesh in one color space.", mesh, document.file));
        }

        primitives.push_back(&primitive);
    }

    if (primitives.empty()) {
        return std::nullopt;
    }

    SplatData3D cloud;
    cloud.colorSpace = toColorSpace(primitives.front()->gaussianSplatting->colorSpace);
    std::vector<SplatData3D> parts;
    for (const gltf::GltfMesh3D::Primitive* primitive : primitives) {
        parts.push_back(primitive->gaussianSplatting->spzBufferView ? decodeVertices(document, mesh, *primitive) : readVertices(document, *primitive));
        cloud.degree = std::max(cloud.degree, parts.back().degree);
    }

    for (std::size_t part = 0; part < parts.size(); ++part) {
        append(document, *primitives[part], parts[part], cloud);
        parts[part] = {};
    }

    try {
        cloud.validate();
    } catch (const std::invalid_argument& error) {
        throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::InvalidValue, std::format("The gaussian splats of mesh {} of the glTF file \"{}\" do not draw. {}", mesh, document.file, error.what()));
    }

    return cloud;
}

// The attributes hold one value for each vertex, and each coefficient of the harmonics is an attribute of its own, while a splat keeps its coefficients one after another.
SplatData3D GltfSplats3D::readVertices(const gltf::GltfDocument3D& document, const gltf::GltfMesh3D::Primitive& primitive) {
    using Splatting = gltf::GltfMesh3D::Primitive::GaussianSplatting;
    const auto readAttribute = [&document, &primitive](std::string_view name) { return gltf::AccessorReader3D::readFloats(document, *primitive.findAttribute(name)); };
    const std::vector<float> positions = readAttribute("POSITION");
    const std::vector<float> rotations = readAttribute(Splatting::kRotation);
    const std::vector<float> scales = readAttribute(Splatting::kScale);
    SplatData3D vertices;
    vertices.degree = primitive.gaussianSplatting->degree;
    vertices.opacities = readAttribute(Splatting::kOpacity);
    const std::size_t count = vertices.opacities.size();
    vertices.positions.reserve(count);
    vertices.rotations.reserve(count);
    vertices.scales.reserve(count);
    for (std::size_t vertex = 0; vertex < count; ++vertex) {
        vertices.positions.push_back({positions[vertex * 3], positions[vertex * 3 + 1], positions[vertex * 3 + 2]});
        vertices.rotations.push_back({.x = rotations[vertex * 4], .y = rotations[vertex * 4 + 1], .z = rotations[vertex * 4 + 2], .w = rotations[vertex * 4 + 3]});
        vertices.scales.push_back({scales[vertex * 3], scales[vertex * 3 + 1], scales[vertex * 3 + 2]});
    }

    const std::size_t coefficients = SplatData3D::getCoefficientCount(vertices.degree);
    vertices.harmonics.resize(count * coefficients);
    std::size_t place = 0;
    for (int level = 0; level <= vertices.degree; ++level) {
        for (int coefficient = 0; coefficient <= level * 2; ++coefficient) {
            const std::vector<float> values = readAttribute(Splatting::getCoefficient(level, coefficient));
            for (std::size_t vertex = 0; vertex < count; ++vertex) {
                vertices.harmonics[vertex * coefficients + place] = {values[vertex * 3], values[vertex * 3 + 1], values[vertex * 3 + 2]};
            }

            ++place;
        }
    }

    return vertices;
}

// A compressed file holds a splat for each vertex, and its values take the place of the attributes, whose accessors only tell how many there are.
SplatData3D GltfSplats3D::decodeVertices(const gltf::GltfDocument3D& document, std::size_t mesh, const gltf::GltfMesh3D::Primitive& primitive) {
    SplatData3D vertices;
    try {
        vertices = SplatData3D::fromSpz(document.getViewBytes(*primitive.gaussianSplatting->spzBufferView), document.file, SplatData3D::Axes::LeftUpFront);
    } catch (const std::runtime_error& error) {
        throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::CompressedData, error.what());
    }

    const std::uint64_t count = document.accessors.at(*primitive.findAttribute("POSITION")).count;
    if (vertices.size() != count) {
        throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::CompressedData, std::format("The compressed gaussian splats of mesh {} of the glTF file \"{}\" are {}, while the attributes of their primitive hold {} vertices. Export the model again from the tool that made it.", mesh, document.file, vertices.size(), count));
    }

    return vertices;
}

// The points of a primitive are its vertices in the order of its indices, or every vertex in its order without indices. The coefficients of the degrees past the degree of the primitive stay 0.
void GltfSplats3D::append(const gltf::GltfDocument3D& document, const gltf::GltfMesh3D::Primitive& primitive, const SplatData3D& vertices, SplatData3D& cloud) {
    std::vector<std::uint32_t> points;
    if (primitive.indices) {
        points = gltf::AccessorReader3D::readUnsigned(document, *primitive.indices);
    } else {
        points.resize(vertices.size());
        std::iota(points.begin(), points.end(), 0U);
    }

    const std::size_t held = SplatData3D::getCoefficientCount(vertices.degree);
    const std::size_t coefficients = SplatData3D::getCoefficientCount(cloud.degree);
    for (const std::uint32_t vertex : points) {
        if (vertex >= vertices.size()) {
            throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::InvalidIndex, std::format("A primitive of gaussian splats of the glTF file \"{}\" names the point {} past its {} vertices. Export the model again from the tool that made it, so it follows glTF 2.0.", document.file, vertex, vertices.size()));
        }

        cloud.positions.push_back(vertices.positions[vertex]);
        cloud.rotations.push_back(vertices.rotations[vertex]);
        cloud.scales.push_back(vertices.scales[vertex]);
        cloud.opacities.push_back(vertices.opacities[vertex]);
        const auto first = vertices.harmonics.begin() + static_cast<std::ptrdiff_t>(vertex * held);
        cloud.harmonics.insert(cloud.harmonics.end(), first, first + static_cast<std::ptrdiff_t>(held));
        cloud.harmonics.resize(cloud.harmonics.size() + coefficients - held);
    }
}

SplatData3D::ColorSpace GltfSplats3D::toColorSpace(gltf::GltfMesh3D::Primitive::GaussianSplatting::ColorSpace value) noexcept {
    return value == gltf::GltfMesh3D::Primitive::GaussianSplatting::ColorSpace::LinRec709Display ? SplatData3D::ColorSpace::Linear : SplatData3D::ColorSpace::Srgb;
}

} // namespace haylen::graphics3d
