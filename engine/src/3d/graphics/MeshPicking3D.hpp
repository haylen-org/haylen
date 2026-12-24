#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "3d/graphics/FrustumCut3D.hpp"
#include "haylen/3d/animation/MorphTargets3D.hpp"
#include "haylen/3d/animation/SkinWeights3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/spatial/MeshBvh3D.hpp"
#include "haylen/math/DualQuat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// What a pickable mesh keeps on the CPU for the rays that pick it: its vertices, the triangles of its first level and, for a mesh that the GPU bends, its skin and its morph targets. A ray meets the mesh as it was made through a tree of its triangles, and a posed mesh through every triangle of its vertices bent as the vertex stages bend them, which stay for the next ray that meets the same pose, such as that of the other copies of a batch.
class MeshPicking3D final {
  public:
    // Takes the corners of every triangle of the mesh, three vertices each, and the submeshes of its first level.
    MeshPicking3D(const MeshData3D& data, std::vector<std::uint32_t> meshCorners, std::span<const MeshData3D::Submesh> submeshes);

    // Keeps the skin and the morph targets, either of which may be missing.
    void setDeformation(const animation3d::SkinWeights3D* skinWeights, const animation3d::MorphTargets3D* morphTargets);

    // The next ray builds the tree again.
    void updateVertices(const MeshData3D& data, std::size_t firstVertex);
    void updateIndices(std::span<const std::uint32_t> values, std::size_t firstIndex);

    [[nodiscard]] std::optional<Mesh3D::Hit> raycast(const math::Ray3D& ray);
    [[nodiscard]] std::optional<Mesh3D::Hit> raycast(const math::Ray3D& ray, const Mesh3D::Pose& pose);
    void raycastAll(const math::Ray3D& ray, std::vector<Mesh3D::Hit>& hits);
    void raycastAll(const math::Ray3D& ray, const Mesh3D::Pose& pose, std::vector<Mesh3D::Hit>& hits);

    // Whether the frustum reaches a triangle of the mesh in the pose, or holds every one of them for a whole mesh.
    [[nodiscard]] bool isReached(const FrustumCut3D& frustum, const Mesh3D::Pose& pose, bool whole);

  private:
    // The most influences of a vertex of a skin.
    static constexpr std::size_t kMostInfluences = 8;

    // The vertices of the pose that a ray met last, with the palette, the weights and the way of its skin, which tell whether the next ray meets the same one.
    struct Posed {
        std::vector<math::Vec3> positions;
        std::vector<math::Vec3> normals;
        std::vector<float> palette;
        std::vector<float> morphWeights;
        std::vector<math::DualQuat> turns;
        bool dualQuaternions = false;
        bool bent = false;
    };

    [[nodiscard]] std::array<std::uint32_t, 3> getVertices(std::size_t triangle) const noexcept;
    void buildTree();
    void bend(const Mesh3D::Pose& pose);
    void bendByMatrices(std::size_t vertex);
    void bendByDualQuaternions(std::size_t vertex);

    // Where the ray meets a triangle of the pose, or nothing.
    [[nodiscard]] std::optional<spatial3d::MeshBvh3D::Hit> meetBent(const math::Ray3D& ray, std::size_t triangle) const;

    // Completes a hit of a triangle with the submesh and what the normals and the texture coordinates give at the weights of its corners.
    [[nodiscard]] Mesh3D::Hit describe(const spatial3d::MeshBvh3D::Hit& found, std::span<const math::Vec3> shownNormals) const;

    // Fills `hits` with the hits that the last ray met, each completed.
    void describeAll(std::span<const math::Vec3> shownNormals, std::vector<Mesh3D::Hit>& hits) const;

    std::vector<math::Vec3> positions;
    std::vector<math::Vec3> normals;
    std::vector<math::Vec2> uv0;
    std::vector<std::uint32_t> corners;

    // The submesh and the first corner of each triangle of the first level.
    std::vector<std::uint32_t> triangleSubmeshes;
    std::vector<std::uint32_t> triangleCorners;
    std::unique_ptr<spatial3d::MeshBvh3D> tree;

    // The hits of the last ray that asked for all of them, whose storage the next one reuses.
    std::vector<spatial3d::MeshBvh3D::Hit> met;
    std::optional<animation3d::SkinWeights3D> skin;
    std::optional<animation3d::MorphTargets3D> morphs;
    Posed posed;
};

} // namespace haylen::graphics3d
