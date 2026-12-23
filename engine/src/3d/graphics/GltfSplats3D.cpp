#include "3d/graphics/GltfSplats3D.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <numeric>
#include <stdexcept>
#include <string>
#include <string_view>

#include "haylen/3d/gltf/AccessorReader.hpp"
#include "haylen/3d/gltf/ReadError.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

std::optional<SplatData3D> GltfSplats3D::read(const gltf::Document& document, std::size_t mesh) {
    const gltf::Mesh& source = document.meshes.at(mesh);
    std::optional<gltf::Mesh::Primitive::GaussianSplatting::ColorSpace> colorSpace;
    int degree = 0;
    for (const gltf::Mesh::Primitive& primitive : source.primitives) {
        if (!primitive.gaussianSplatting) {
            continue;
        }

        if (colorSpace && *colorSpace != primitive.gaussianSplatting->colorSpace) {
            throw gltf::ReadError(gltf::ReadError::Problem::InvalidValue, std::format("The gaussian splats of mesh {} of the glTF file \"{}\" lie in two color spaces, which one cloud of a mesh does not draw. Export every primitive of splats of the mesh in one color space.", mesh, document.file));
        }

        colorSpace = primitive.gaussianSplatting->colorSpace;
        degree = std::max(degree, primitive.gaussianSplatting->degree);
    }

    if (!colorSpace) {
        return std::nullopt;
    }

    SplatData3D cloud;
    cloud.degree = degree;
    cloud.colorSpace = toColorSpace(*colorSpace);
    for (const gltf::Mesh::Primitive& primitive : source.primitives) {
        if (primitive.gaussianSplatting) {
            append(document, primitive, degree, cloud);
        }
    }

    try {
        cloud.validate();
    } catch (const std::invalid_argument& error) {
        throw gltf::ReadError(gltf::ReadError::Problem::InvalidValue, std::format("The gaussian splats of mesh {} of the glTF file \"{}\" do not draw. {}", mesh, document.file, error.what()));
    }

    return cloud;
}

// The points of a primitive are its vertices in the order of its indices, or every vertex in its order without indices. The coefficients of the degrees past the degree of the primitive stay 0.
void GltfSplats3D::append(const gltf::Document& document, const gltf::Mesh::Primitive& primitive, int degree, SplatData3D& cloud) {
    const auto vertices = static_cast<std::size_t>(document.accessors.at(*primitive.findAttribute("POSITION")).count);
    std::vector<std::uint32_t> points;
    if (primitive.indices) {
        points = gltf::AccessorReader::readUnsigned(document, *primitive.indices);
    } else {
        points.resize(vertices);
        std::iota(points.begin(), points.end(), 0U);
    }

    const std::vector<float> positions = readAttribute(document, primitive, "POSITION", 3, points);
    const std::vector<float> rotations = readAttribute(document, primitive, gltf::Mesh::Primitive::GaussianSplatting::kRotation, 4, points);
    const std::vector<float> scales = readAttribute(document, primitive, gltf::Mesh::Primitive::GaussianSplatting::kScale, 3, points);
    const std::vector<float> opacities = readAttribute(document, primitive, gltf::Mesh::Primitive::GaussianSplatting::kOpacity, 1, points);
    for (std::size_t point = 0; point < points.size(); ++point) {
        cloud.positions.push_back({positions[point * 3], positions[point * 3 + 1], positions[point * 3 + 2]});
        cloud.rotations.push_back({.x = rotations[point * 4], .y = rotations[point * 4 + 1], .z = rotations[point * 4 + 2], .w = rotations[point * 4 + 3]});
        cloud.scales.push_back({scales[point * 3], scales[point * 3 + 1], scales[point * 3 + 2]});
        cloud.opacities.push_back(opacities[point]);
    }

    // Each splat keeps its coefficients one after another, degree by degree, so the coefficients of each attribute land at their place in every splat.
    const std::size_t first = cloud.harmonics.size();
    const std::size_t coefficients = SplatData3D::getCoefficientCount(degree);
    cloud.harmonics.resize(first + points.size() * coefficients);
    std::size_t place = 0;
    for (int level = 0; level <= primitive.gaussianSplatting->degree; ++level) {
        for (int coefficient = 0; coefficient <= level * 2; ++coefficient) {
            const std::string name = gltf::Mesh::Primitive::GaussianSplatting::getCoefficient(level, coefficient);
            const std::vector<float> values = readAttribute(document, primitive, name, 3, points);
            for (std::size_t point = 0; point < points.size(); ++point) {
                cloud.harmonics[first + point * coefficients + place] = {values[point * 3], values[point * 3 + 1], values[point * 3 + 2]};
            }

            ++place;
        }
    }
}

// The values of an attribute at each point, `components` floats for each one. A point past the vertices of the primitive is refused.
std::vector<float> GltfSplats3D::readAttribute(const gltf::Document& document, const gltf::Mesh::Primitive& primitive, std::string_view name, std::size_t components, const std::vector<std::uint32_t>& points) {
    const std::vector<float> values = gltf::AccessorReader::readFloats(document, *primitive.findAttribute(name));
    const std::size_t vertices = values.size() / components;
    std::vector<float> gathered(points.size() * components);
    for (std::size_t point = 0; point < points.size(); ++point) {
        const std::uint32_t vertex = points[point];
        if (vertex >= vertices) {
            throw gltf::ReadError(gltf::ReadError::Problem::InvalidIndex, std::format("A primitive of gaussian splats of the glTF file \"{}\" names the point {} past its {} vertices. Export the model again from the tool that made it, so it follows glTF 2.0.", document.file, vertex, vertices));
        }

        std::copy_n(values.begin() + static_cast<std::ptrdiff_t>(vertex * components), components, gathered.begin() + static_cast<std::ptrdiff_t>(point * components));
    }

    return gathered;
}

SplatData3D::ColorSpace GltfSplats3D::toColorSpace(gltf::Mesh::Primitive::GaussianSplatting::ColorSpace value) noexcept {
    return value == gltf::Mesh::Primitive::GaussianSplatting::ColorSpace::LinRec709Display ? SplatData3D::ColorSpace::Linear : SplatData3D::ColorSpace::Srgb;
}

} // namespace haylen::graphics3d
