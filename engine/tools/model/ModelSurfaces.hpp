#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <vector>

#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "model/TextureLevels.hpp"

namespace haylen::tools::model {

// The model that an impostor shows or that a bake of light lights: its meshes joined at rest into triangles, the sphere around them and what the materials of the file show at each point of them, read from their images.
class ModelSurfaces final {
  public:
    struct Triangle {
        std::array<std::uint32_t, 3> vertices{};
        std::size_t slot = 0;

        // The area of the triangle in each set of texture coordinates.
        std::array<float, 2> coordinateAreas{};
    };

    // A point of a triangle by the shares of its corners, seen from the front of the triangle or from its back, with the samples of the view that the triangle covers, which pick the levels of its textures.
    struct Point {
        std::size_t triangle = 0;
        math::Vec3 shares{};
        bool front = true;
        float samples = 1.0F;
    };

    // What a point shows: its color and the light it gives off in linear light, its normal in the space of the model, and its occlusion, roughness and metallic share.
    struct Look {
        math::Vec3 color{};
        math::Vec3 emission{};
        math::Vec3 normal{};
        math::Vec3 surface{1.0F, 1.0F, 0.0F};
    };

    // Takes the meshes at and under the node of the name, or the scene of the file for an empty name. The document and the data of its model outlive it. Throws as `graphics3d::ModelShape3D` does, and `std::invalid_argument` for a model without a triangle.
    ModelSurfaces(const gltf::GltfDocument3D& source, const graphics3d::ModelData3D& model, std::string_view node);

    ModelSurfaces(const ModelSurfaces&) = delete;
    ModelSurfaces& operator=(const ModelSurfaces&) = delete;

    [[nodiscard]] std::span<const math::Vec3> getPositions() const noexcept {
        return mesh.positions;
    }
    [[nodiscard]] std::span<const Triangle> getTriangles() const noexcept {
        return triangles;
    }
    [[nodiscard]] const math::Box3D& getBox() const noexcept {
        return box;
    }

    // The radius of the sphere around the middle of the box that holds every triangle.
    [[nodiscard]] float getRadius() const noexcept {
        return radius;
    }

    // Whether no part of the model takes light, so its impostor takes none either.
    [[nodiscard]] bool isUnlit() const noexcept {
        return unlit;
    }

    // A strength that no light that a point gives off passes, 0 for a model without a light of its own.
    [[nodiscard]] float getEmissionStrength() const noexcept {
        return emissionStrength;
    }

    [[nodiscard]] bool isDoubleSided(const Triangle& triangle) const noexcept {
        return slots[triangle.slot].options.doubleSided;
    }

    // The options of the material of a triangle, without its textures.
    [[nodiscard]] const graphics3d::Material3D::Options& getMaterial(const Triangle& triangle) const noexcept {
        return slots[triangle.slot].options;
    }

    // Whether the surface covers a sample at the point, which a surface that lets light through does for the share of the thresholds from 0 to 1 that its alpha reaches.
    [[nodiscard]] bool covers(const Point& point, float threshold) const;
    [[nodiscard]] Look getLook(const Point& point) const;

  private:
    // What a texture holds: colors in sRGB, plain values or the directions of a normal map.
    enum class Content : std::uint8_t {
        Colors,
        Values,
        Directions,
    };

    using ImageKey = std::tuple<std::size_t, Content>;

    // A texture of a material with the rows that turn the texture coordinates of the mesh into its own.
    struct Map {
        const TextureLevels* levels = nullptr;
        gltf::GltfSampler3D::Wrap wrapU = gltf::GltfSampler3D::Wrap::Repeat;
        gltf::GltfSampler3D::Wrap wrapV = gltf::GltfSampler3D::Wrap::Repeat;
        std::array<std::array<float, 4>, 2> rows{};
        std::size_t set = 0;
    };

    // The material of a slot of the joined mesh.
    struct Slot {
        graphics3d::Material3D::Options options{};
        std::optional<Map> baseColor{};
        std::optional<Map> metallicRoughness{};
        std::optional<Map> normal{};
        std::optional<Map> occlusion{};
        std::optional<Map> emissive{};
    };

    // Images longer than this hold more than any view shows, so they read from their smaller levels.
    static constexpr int kMaxImageSize = 2048;

    void collectTriangles();
    [[nodiscard]] Slot readSlot(const graphics3d::ModelData3D& model, std::optional<std::size_t> material);
    [[nodiscard]] std::optional<Map> readMap(const std::optional<gltf::GltfMaterial3D::TextureInfo>& info, const graphics3d::Material3D::TextureTransform& transform, Content content);
    [[nodiscard]] const TextureLevels& readImage(std::size_t image, Content content);

    // The value of a texture at a point, from the level whose texels fit the samples of the view.
    [[nodiscard]] std::array<float, 4> read(const Map& map, const Point& point) const;
    [[nodiscard]] std::array<float, 4> readTexel(const Map& map, const TextureLevels::Level& level, int column, int row) const;
    [[nodiscard]] static int wrap(int place, int size, gltf::GltfSampler3D::Wrap wrap) noexcept;
    [[nodiscard]] math::Vec2 getCoordinates(const Map& map, std::size_t vertex) const;

    // The base color of a point with its alpha, which its vertex colors and its texture multiply.
    [[nodiscard]] std::array<float, 4> getBaseColor(const Slot& slot, const Point& point) const;
    [[nodiscard]] math::Vec3 getNormal(const Slot& slot, const Point& point) const;

    const gltf::GltfDocument3D& document;
    graphics3d::MeshData3D mesh;
    std::vector<Triangle> triangles;
    std::vector<Slot> slots;
    std::map<ImageKey, TextureLevels> images;
    math::Box3D box{};
    float radius = 0.0F;
    float emissionStrength = 0.0F;
    bool unlit = false;
};

} // namespace haylen::tools::model
