#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <span>

#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfMesh3D.hpp"
#include "haylen/3d/graphics/LineData3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/graphics/PointData3D.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

// Reads the primitives of lines and of points of a mesh of a glTF document as the lines and the points of a model, each kind joined into one set of data, without the points of gaussian splats and those with an octree, which `GltfClouds3D` reads. The colors hold what glTF draws them in without lighting: the base color of the material times the color of each vertex, with the light that the material gives off on top, and the alpha that its alpha mode leaves.
class GltfStrokes3D final {
  public:
    struct Result {
        std::shared_ptr<const LineData3D> lines{};
        std::shared_ptr<const PointData3D> points{};

        // The primitives that no line or point draws, since a skin or morph targets move their vertices.
        std::size_t skipped = 0;
    };

    // How a material of the file colors the vertices of its lines and points, without a material as they are.
    class Shade final {
      public:
        Shade() = default;
        explicit Shade(const Material3D::Options& material) noexcept;

        // The color of a vertex in sRGB from its own linear one.
        [[nodiscard]] math::Color apply(const math::Color& vertex) const noexcept;

      private:
        math::Color base = math::Color::white();
        math::Color light = math::Color::transparent();
        Material3D::AlphaMode alphaMode = Material3D::AlphaMode::Blend;
        float alphaCutoff = 0.0F;
    };

    // The shade of the material of a primitive among those of the model.
    [[nodiscard]] static Shade getShade(const gltf::GltfMesh3D::Primitive& primitive, std::span<const ModelData3D::Material> materials) noexcept;

    // Throws as `ModelData3D::fromGltf` does. Without materials, the colors are those of the vertices.
    [[nodiscard]] static Result read(const gltf::GltfDocument3D& document, std::size_t mesh, bool skinned, std::span<const ModelData3D::Material> materials);

    // How many primitives of lines and points a mesh holds, besides those of gaussian splats and those with an octree.
    [[nodiscard]] static std::size_t count(const gltf::GltfDocument3D& document, std::size_t mesh);

  private:
    [[nodiscard]] static bool draws(const gltf::GltfMesh3D::Primitive& primitive) noexcept;
    static void append(const gltf::GltfDocument3D& document, const gltf::GltfMesh3D::Primitive& primitive, bool repeatsLoops, std::span<const ModelData3D::Material> materials, LineData3D& lines);
    static void append(const gltf::GltfDocument3D& document, const gltf::GltfMesh3D::Primitive& primitive, std::span<const ModelData3D::Material> materials, PointData3D& points);
};

} // namespace haylen::graphics3d
