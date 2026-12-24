#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "3d/navigation/NavVolumeState3D.hpp"
#include "haylen/3d/navigation/NavVolume3D.hpp"
#include "haylen/3d/navigation/SourceGeometry3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Triangle3D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::navigation3d {

// Bakes the octree of a navigation volume. A node is closed when a triangle of the geometry touches it grown by the radius of the agent, when it lies outside the bounds or when a volume of the area `none` holds it, open with one area when nothing splits it, and a branch of eight children otherwise, down to single voxels. The parts of the space two levels below the root bake side by side on the task pool, into the same nodes a bake on one thread makes. Then the open leaves become cells, and each cell learns the cells across its faces.
class VolumeBaker3D final {
  public:
    [[nodiscard]] static std::shared_ptr<NavVolume3D::State> bake(const SourceGeometry3D& source, const NavVolume3D::Settings& settings, core::JobSystem* jobs);

  private:
    using Node = NavVolume3D::State::Node;
    using NodeKind = NavVolume3D::State::NodeKind;
    using Voxel = NavVolume3D::State::Voxel;

    // A volume of the geometry: a convex outline on the ground between two heights, with its area in the volume, where 0 closes the space.
    struct Prism {
        std::vector<math::Vec2> outline;
        float bottom = 0.0F;
        float top = 0.0F;
        std::uint8_t area = 0;
    };

    // What every part of a bake reads.
    struct Space {
        math::Vec3 origin;
        float cellSize = 0.0F;
        float radius = 0.0F;
        Voxel extent{};
        std::vector<math::Triangle3D> triangles;
        std::vector<math::Box3D> triangleBounds;
        std::vector<Prism> prisms;
    };

    // The nodes of one part of the space below its root, and the stacks of the triangles and volumes that reach each level.
    struct Part {
        Voxel min{};
        int level = 0;
        Node root;
        std::vector<Node> nodes;
        std::vector<std::uint32_t> triangles;
        std::vector<std::uint32_t> prisms;
    };

    // The cells of the volume a bake of its faces reads in chunks of this many cells.
    static constexpr std::size_t kFaceChunk = 4096;

    // The levels below the root whose nodes bake as parts on the task pool.
    static constexpr int kPartDepth = 2;

    [[nodiscard]] static Space makeSpace(const SourceGeometry3D& source, const NavVolume3D::Settings& settings, NavVolume3D::State& state);
    // The box of a node, which ends where the space does.
    [[nodiscard]] static math::Box3D getNodeBox(const Space& space, Voxel min, int level) noexcept;

    // Bakes the node of a part, with the triangles and volumes from the ranges of the stacks of the part that may reach it, and returns it, adding the nodes below it to the part.
    [[nodiscard]] static Node bakeNode(const Space& space, Part& part, Voxel min, int level, std::pair<std::size_t, std::size_t> triangles, std::pair<std::size_t, std::size_t> prisms);

    // Bakes the levels above the parts as the root does, taking the parts in their order from `next`, and puts the nodes of each part in place under them.
    [[nodiscard]] static Node joinParts(std::vector<Node>& nodes, std::span<const Part> parts, std::size_t& next, int depth);

    // The leaf that eight children of one kind and area make, or nothing.
    [[nodiscard]] static std::optional<Node> mergeLeaves(std::span<const Node> children) noexcept;

    // The area of a voxel by the last volume that holds its center, the area `open` outside every volume, or 0 for a closed voxel.
    [[nodiscard]] static std::uint8_t getVoxelArea(const Space& space, const Part& part, Voxel voxel, std::pair<std::size_t, std::size_t> prisms) noexcept;

    [[nodiscard]] static bool contains(const Prism& prism, math::Vec2 point) noexcept;
    [[nodiscard]] static bool overlaps(const Prism& prism, const math::Box3D& box) noexcept;

    static void collectCells(NavVolume3D::State& state, std::uint32_t index, Voxel min, int level);
    static void connectCells(NavVolume3D::State& state, core::JobSystem* jobs);
};

} // namespace haylen::navigation3d
