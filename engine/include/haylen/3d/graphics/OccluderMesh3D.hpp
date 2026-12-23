#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The shape of an occluder on the CPU: a few triangles that lie inside the mesh they stand for, so what they hide is hidden by the mesh too. It never changes once it is made, so any number of occluders and worlds share one.
class OccluderMesh3D final {
  public:
    // The most triangles of an occluder mesh.
    static constexpr std::size_t kMaxTriangles = 16384;

    // How a mesh becomes an occluder: the triangles it aims for, and the farthest that its surface moves as a share of the size of the mesh.
    struct Options {
        std::size_t triangles = 128;
        float maxError = 0.05F;
    };

    // A side of the triangles between two vertices and the two triangles that meet there, or `kNoTriangle` for each one that lacks, in `first` and `second`.
    struct Edge {
        std::uint32_t start = 0;
        std::uint32_t end = 0;
        std::uint32_t first = 0;
        std::uint32_t second = 0;
    };

    static constexpr std::uint32_t kNoTriangle = 0xFFFFFFFFU;

    // Makes the occluder of a mesh from the triangles of its first level of detail: it simplifies them without their attributes and moves the surface of a solid, a closed mesh whose triangles face out of it, inward by more than the simplification moved it. An open mesh, such as a wall without thickness, and a room whose triangles face into it have no inside to move into, so only the triangles of their flat parts join. Throws `std::invalid_argument` for a mesh that breaks the rules of meshes, a count of triangles from outside 1 to `kMaxTriangles`, an error that is not a finite number of 0 or more, and a mesh that keeps more triangles than an occluder takes.
    [[nodiscard]] static std::shared_ptr<const OccluderMesh3D> create(const MeshData3D& mesh, const Options& options);
    [[nodiscard]] static std::shared_ptr<const OccluderMesh3D> create(const MeshData3D& mesh) {
        return create(mesh, Options{});
    }

    // The square of one meter on the plane of `x` and `y` around the origin, which the transform of an occluder sizes and places.
    [[nodiscard]] static const std::shared_ptr<const OccluderMesh3D>& getSquare();

    [[nodiscard]] std::span<const math::Vec3> getPositions() const noexcept {
        return positions;
    }

    // Three vertices for each triangle.
    [[nodiscard]] std::span<const std::uint32_t> getIndices() const noexcept {
        return indices;
    }

    [[nodiscard]] std::span<const Edge> getEdges() const noexcept {
        return edges;
    }

    [[nodiscard]] std::size_t getTriangleCount() const noexcept {
        return indices.size() / 3;
    }

    // Whether two triangles meet at every edge and run along it in opposite ways, so the mesh has an inside and its triangles hide from their front alone.
    [[nodiscard]] bool isClosed() const noexcept {
        return closed;
    }

    [[nodiscard]] const math::Sphere3D& getBounds() const noexcept {
        return bounds;
    }

  private:
    // An edge as the triangles run along it, its vertices in their order from the smaller to the larger one.
    struct Side {
        std::uint32_t low = 0;
        std::uint32_t high = 0;
        std::uint32_t triangle = 0;
        bool forward = false;
    };

    OccluderMesh3D(std::vector<math::Vec3> points, std::vector<std::uint32_t> corners);

    void findEdges();

    // The volume that the triangles of a closed mesh enclose, which is negative where they face into it.
    [[nodiscard]] double getVolume() const noexcept;

    // Moves the triangles against their normals by the distance and returns whether they all still face their way, which triangles do not where the mesh is thinner than the distance.
    [[nodiscard]] static bool shrink(MeshData3D& mesh, float distance);

    std::vector<math::Vec3> positions;
    std::vector<std::uint32_t> indices;
    std::vector<Edge> edges;
    math::Sphere3D bounds;
    bool closed = false;

    // The error of the triangles that lie flat, as a share of the size of the mesh. The simplification measures distances through squares in single precision, whose rounding alone reaches almost this share on a flat wall of many triangles.
    static constexpr float kFlatError = 2e-4F;

    // How many times the distance of a shrink a vertex may travel, where sharp corners need more than their faces do.
    static constexpr float kMaxTravel = 4.0F;

    // How far a solid shrinks as a multiple of the error that its simplification reports, which is an estimate of how far the surface moved.
    static constexpr float kShrinkShare = 2.0F;

    // How many errors a simplification tries, each half of the one before, until the shape holds its shrink, before the whole mesh stays.
    static constexpr int kAttempts = 8;
};

} // namespace haylen::graphics3d
