#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/World.hpp"

namespace haylen::core {
class FrameClock;
class JobSystem;
} // namespace haylen::core

namespace haylen::nodes3d {
class NodeTree3D;
}

namespace haylen::navigation3d {

// The navigation meshes of a world of nodes by their names, each with the crowd in which the agents of the world walk it, which the navigation plugin steps while the world runs.
class WorldMeshes3D final {
  public:
    // A mesh under its name with its crowd, the largest radius that the crowd takes and the place in the world that the zero of the mesh stands for, which stays as the origin of the tree moves. The agents and the obstacles of the nodes hold the place they joined, so its mesh and its crowd last until they left it.
    struct Place {
        std::string name{};
        std::shared_ptr<NavMesh3D> mesh{};
        std::shared_ptr<Crowd3D> crowd{};
        float maxAgentRadius = 0.0F;
        math::DVec3 origin{};

        // The point of the mesh at a position of the tree, and the position of the tree at a point of the mesh.
        [[nodiscard]] math::Vec3 toMesh(const nodes3d::NodeTree3D& nodes, math::Vec3 position) const noexcept;
        [[nodiscard]] math::Vec3 toTree(const nodes3d::NodeTree3D& nodes, math::Vec3 point) const noexcept;
    };

    // The part of the world that holds its meshes, which end with it.
    class Part final : public nodes::World::Part {
      public:
        explicit Part(std::shared_ptr<WorldMeshes3D> held) noexcept : meshes(std::move(held)) {}

        [[nodiscard]] const std::shared_ptr<WorldMeshes3D>& getMeshes() const noexcept {
            return meshes;
        }

      private:
        std::shared_ptr<WorldMeshes3D> meshes;
    };

    // An agent that moves slower than this, in meters per second, stands.
    static constexpr float kRestingSpeed = 0.01F;

    // Takes the world, which outlives its parts, and its tree of 3D.
    WorldMeshes3D(const nodes::World& owner, const std::shared_ptr<nodes3d::NodeTree3D>& ownerTree) noexcept : world(owner), tree(ownerTree) {}

    WorldMeshes3D(const WorldMeshes3D&) = delete;
    WorldMeshes3D& operator=(const WorldMeshes3D&) = delete;

    // Keeps the mesh under the name with a new crowd, in place of the mesh that the name had, and returns the crowd. The mesh stands at its origin, or at the one that the tree has now without one. Throws `std::invalid_argument` for options out of their range.
    std::shared_ptr<Crowd3D> set(std::string_view name, std::shared_ptr<NavMesh3D> mesh, const Crowd3D::Options& options, const std::optional<math::DVec3>& origin);
    void remove(std::string_view name);

    // The mesh of the name, or null.
    [[nodiscard]] std::shared_ptr<const Place> find(std::string_view name) const;
    [[nodiscard]] const std::vector<std::shared_ptr<const Place>>& getPlaces() const noexcept {
        return places;
    }

    // How far from its own points a mesh or a crowd lies in the tree, or nothing for one that the world does not hold.
    [[nodiscard]] std::optional<math::Vec3> findOffset(const NavMesh3D& mesh) const;
    [[nodiscard]] std::optional<math::Vec3> findOffset(const Crowd3D& crowd) const;

    [[nodiscard]] bool holds(const nodes3d::NodeTree3D& nodes) const noexcept;

    // Steps every crowd unless the world is paused or the pause of the game holds its tree.
    void step(const core::FrameClock& clock, float deltaSeconds, core::JobSystem& jobs);

    // Whether an agent moves or has a way to go while the world runs.
    [[nodiscard]] bool isMoving(const core::FrameClock& clock);

  private:
    // Where the zero of the mesh of a place lies in the tree, or nothing without a place or once the tree ended.
    [[nodiscard]] std::optional<math::Vec3> getOffset(const Place* place) const noexcept;
    [[nodiscard]] bool isRunning(const core::FrameClock& clock) const;
    [[nodiscard]] bool isMoving(const Crowd3D& crowd);

    const nodes::World& world;
    std::weak_ptr<nodes3d::NodeTree3D> tree;
    std::vector<std::shared_ptr<const Place>> places;
    std::vector<float> velocities;
};

} // namespace haylen::navigation3d
