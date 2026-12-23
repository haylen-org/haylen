#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/3d/navigation/NavMesh3D.hpp"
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
    // A mesh under its name with its crowd and the largest radius that the crowd takes. The agents and the obstacles of the nodes hold the place they joined, so its mesh and its crowd last until they left it.
    struct Place {
        std::string name{};
        std::shared_ptr<NavMesh3D> mesh{};
        std::shared_ptr<Crowd3D> crowd{};
        float maxAgentRadius = 0.0F;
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

    // Keeps the mesh under the name with a new crowd, in place of the mesh that the name had, and returns the crowd. Throws `std::invalid_argument` for options out of their range.
    std::shared_ptr<Crowd3D> set(std::string_view name, std::shared_ptr<NavMesh3D> mesh, const Crowd3D::Options& options);
    void remove(std::string_view name);

    // The mesh of the name, or null.
    [[nodiscard]] std::shared_ptr<const Place> find(std::string_view name) const;
    [[nodiscard]] const std::vector<std::shared_ptr<const Place>>& getPlaces() const noexcept {
        return places;
    }

    [[nodiscard]] bool holds(const nodes3d::NodeTree3D& nodes) const noexcept;

    // Steps every crowd unless the world is paused or the pause of the game holds its tree.
    void step(const core::FrameClock& clock, float deltaSeconds, core::JobSystem& jobs);

    // Whether an agent moves or has a way to go while the world runs.
    [[nodiscard]] bool isMoving(const core::FrameClock& clock);

  private:
    [[nodiscard]] bool isRunning(const core::FrameClock& clock) const;
    [[nodiscard]] bool isMoving(const Crowd3D& crowd);

    const nodes::World& world;
    std::weak_ptr<nodes3d::NodeTree3D> tree;
    std::vector<std::shared_ptr<const Place>> places;
    std::vector<float> velocities;
};

} // namespace haylen::navigation3d
