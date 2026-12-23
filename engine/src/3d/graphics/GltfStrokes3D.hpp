#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <span>

#include "haylen/3d/gltf/Document.hpp"
#include "haylen/3d/gltf/Mesh.hpp"
#include "haylen/3d/graphics/LineData3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/graphics/PointData3D.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

// Reads the primitives of lines and of points of a mesh of a glTF document as the lines and the points of a model, each kind joined into one set of data, without the points of gaussian splats. The colors hold what glTF draws them in without lighting: the base color of the material times the color of each vertex, with the light that the material gives off on top, and the alpha that its alpha mode leaves.
class GltfStrokes3D final {
  public:
    struct Result {
        std::shared_ptr<const LineData3D> lines{};
        std::shared_ptr<const PointData3D> points{};

        // The primitives that no line or point draws, since a skin or morph targets move their vertices.
        std::size_t skipped = 0;
    };

    // Throws as `ModelData3D::fromGltf` does. Without materials, the colors are those of the vertices.
    [[nodiscard]] static Result read(const gltf::Document& document, std::size_t mesh, bool skinned, std::span<const ModelData3D::Material> materials);

    // How many primitives of lines and points a mesh holds, besides those of gaussian splats.
    [[nodiscard]] static std::size_t count(const gltf::Document& document, std::size_t mesh);

  private:
    [[nodiscard]] static bool draws(const gltf::Mesh::Primitive& primitive) noexcept;
    static void append(const gltf::Document& document, const gltf::Mesh::Primitive& primitive, bool repeatsLoops, std::span<const ModelData3D::Material> materials, LineData3D& lines);
    static void append(const gltf::Document& document, const gltf::Mesh::Primitive& primitive, std::span<const ModelData3D::Material> materials, PointData3D& points);

    // The color of a vertex from its own linear one.
    [[nodiscard]] static math::Color shade(const math::Color& vertex, const ModelData3D::Material* material) noexcept;
};

} // namespace haylen::graphics3d
