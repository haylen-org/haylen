#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/animation/SkinWeights3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::animation3d {
class Pose3D;
class Skin3D;
} // namespace haylen::animation3d

namespace haylen::particles3d {

// The places of a mesh that emitters spawn particles at: its surface, the space inside a closed mesh and its hard edges, each picked evenly by its area, its volume or its length. A skinned mesh bends its places by a pose, so sparks leave the body of a character as it moves. Emitters share a shape, which reads the mesh once.
class MeshShape3D final {
  public:
    // The segments through the inside that a volume keeps, which a particle picks one of, and the angle in radians between two faces past which the edge they share is hard.
    struct Options {
        std::size_t volumeSegments = 4096;
        float edgeAngle = 0.5F;
    };

    // A place with the normal of the surface there, which points out of the mesh. A place inside takes the normal of the surface nearest along its segment, and a place on an edge the mean of the faces that share it.
    struct Place {
        math::Vec3 position{};
        math::Vec3 normal{0.0F, 1.0F, 0.0F};
    };

    // What of the mesh particles spawn at.
    enum class Part : std::uint8_t {
        Surface,
        Volume,
        Edges,
    };

    static constexpr std::size_t kMaxVolumeSegments = 65536;

    // Reads the triangles of the first level of the mesh, with the skin of its own joints and weights, or with the one that the caller gives for a mesh of more influences. Throws `std::invalid_argument` for a mesh without area, a skin of another count of vertices and options out of their ranges.
    MeshShape3D(const graphics3d::MeshData3D& mesh, const Options& options, const animation3d::SkinWeights3D* skinWeights = nullptr);

    // Bends the places by the pose of a skin, as of the last `animation3d::Pose3D::computeModelMatrices` of the pose. Allocates nothing. Throws `std::logic_error` for a mesh without a skin and `std::invalid_argument` for a skin of fewer joints than the mesh names.
    void setPose(const animation3d::Skin3D& skin, const animation3d::Pose3D& pose);

    [[nodiscard]] bool isSkinned() const noexcept {
        return weights.has_value();
    }

    // Whether the mesh closes a space that particles spawn in, and whether it has an edge that is hard or open.
    [[nodiscard]] bool hasVolume() const noexcept {
        return !segments.empty();
    }
    [[nodiscard]] bool hasEdges() const noexcept {
        return !edges.empty();
    }

    // Appends the places of a part as the mesh stands now, for a simulation that picks them by itself, such as one on the GPU, and returns how many entries they have: the running sum of the weight of each entry, then for each triangle of the surface its three corners and their three normals, and for each way through the volume and each edge its two ends and their two normals.
    std::size_t write(Part part, std::vector<float>& values) const;

    // How far the mesh reaches from its origin as it stands now, and how many poses bent it so far.
    [[nodiscard]] float getReach() const noexcept;
    [[nodiscard]] std::uint64_t getPoseRevision() const noexcept {
        return poseRevision;
    }

    [[nodiscard]] Place pickSurface(math::Random& random) const noexcept;
    [[nodiscard]] Place pickVolume(math::Random& random) const noexcept;
    [[nodiscard]] Place pickEdge(math::Random& random) const noexcept;

  private:
    using Triangle = std::array<std::uint32_t, 3>;

    // A point on a triangle by the weights of its corners.
    struct SurfacePoint {
        std::uint32_t triangle = 0;
        math::Vec3 weights{};
    };

    // A straight way through the inside, from where it enters the mesh to where it leaves it.
    struct Segment {
        SurfacePoint from{};
        SurfacePoint to{};
    };

    // An edge between two vertices with the triangles that share it, the same one twice for an open edge.
    struct Edge {
        std::uint32_t from = 0;
        std::uint32_t to = 0;
        std::uint32_t first = 0;
        std::uint32_t second = 0;
    };

    void prepareSurface(const graphics3d::MeshData3D& mesh);
    void prepareVolume(std::size_t count);
    void prepareEdges(float angle);
    [[nodiscard]] bool isClosed() const;

    // The first vertex at the place of each vertex, so the triangles on both sides of a seam share their edges.
    [[nodiscard]] std::vector<std::uint32_t> findSharedVertices() const;
    [[nodiscard]] math::Vec3 getFaceNormal(std::uint32_t triangle) const noexcept;
    [[nodiscard]] Place getPlace(const SurfacePoint& point) const noexcept;
    [[nodiscard]] math::Vec3 getEdgeNormal(const Edge& edge) const noexcept;
    static void append(std::vector<float>& values, math::Vec3 value);
    [[nodiscard]] SurfacePoint pickPoint(math::Random& random) const noexcept;

    // The entry whose share of the running sum holds a number drawn from it.
    [[nodiscard]] static std::size_t pickWeighted(std::span<const float> sums, math::Random& random) noexcept;

    std::vector<Triangle> triangles;
    std::vector<math::Vec3> restPositions;
    std::vector<math::Vec3> restNormals;
    std::vector<math::Vec3> positions;
    std::vector<math::Vec3> normals;
    std::vector<Segment> segments;
    std::vector<Edge> edges;

    // The running sums of the areas of the triangles, the lengths of the segments and the lengths of the edges.
    std::vector<float> areas;
    std::vector<float> depths;
    std::vector<float> lengths;
    std::optional<animation3d::SkinWeights3D> weights;
    std::vector<math::Mat4> palette;
    std::uint64_t poseRevision = 0;
};

} // namespace haylen::particles3d
