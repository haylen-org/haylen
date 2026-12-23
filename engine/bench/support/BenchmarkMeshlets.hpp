#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::bench {

// Counts on the CPU how many triangles of large meshes a culling of their meshlets would spare the GPU, past the triangles that the culling of whole copies, their occlusion and their levels of detail already leave out, so the numbers are the same on every machine. The occluders of a view are all of its surfaces, which is the most that an occlusion culling can hide.
class BenchmarkMeshlets final {
  public:
    // A copy of a mesh, by its place in the list of the meshes, whose transform scales every axis alike.
    struct Copy {
        std::size_t mesh = 0;
        math::Mat4 transform{};
    };

    // The triangles of the copies at their first level, those that the copies that a view shows draw at the levels it picks, and of these the ones whose meshlets lie out of the view, face away from it or lie behind other surfaces, each counted once in this order.
    struct Count {
        std::uint64_t whole = 0;
        std::uint64_t drawn = 0;
        std::uint64_t outside = 0;
        std::uint64_t facingAway = 0;
        std::uint64_t hidden = 0;

        Count& operator+=(const Count& other) noexcept;
    };

    // Splits every level of detail of the meshes into meshlets.
    explicit BenchmarkMeshlets(std::span<const graphics3d::MeshData3D> meshes);

    // Counts what a view of the size in pixels shows of the copies.
    [[nodiscard]] Count count(std::span<const Copy> copies, const graphics3d::Camera3D& camera, math::Vec2 size) const;

  private:
    class DepthImage;

    struct Mesh {
        std::vector<math::Vec3> positions;
        std::vector<graphics3d::MeshData3D::Lod> lods;
        std::vector<graphics3d::MeshTools3D::Meshlets> levels{};
        std::vector<std::uint64_t> triangles{};
        math::Sphere3D sphere;
    };

    // A copy that the view may show, with its level and its sphere in the world.
    struct Shown {
        const Copy* copy = nullptr;
        const Mesh* mesh = nullptr;
        std::uint32_t level = 0;
        math::Sphere3D sphere;
    };

    [[nodiscard]] static math::Sphere3D place(const math::Sphere3D& sphere, const math::Mat4& transform) noexcept;

    // Whether every triangle of the meshlet faces away from the eye, by the cone of their directions.
    [[nodiscard]] static bool facesAway(const graphics3d::MeshTools3D::Meshlet& meshlet, const math::Sphere3D& sphere, const math::Mat4& transform, math::Vec3 eye);
    static void draw(DepthImage& image, const Shown& shown, const math::Mat4& viewProjection);

    std::vector<Mesh> meshes;
};

} // namespace haylen::bench
