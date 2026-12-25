#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/navigation/Crowd2D.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/nodes/World.hpp"

namespace haylen::core {
class FrameClock;
class JobSystem;
} // namespace haylen::core

namespace haylen::nodes2d {
class NodeTree2D;
}

namespace haylen::navigation2d {

// The navigation meshes of a world of nodes by their names, each with the crowd in which the agents of the world walk it, which the navigation plugin steps while the world runs.
class WorldMeshes2D final {
  public:
    // A mesh under its name with its crowd and the largest radius that the crowd takes. The agents and the obstacles of the nodes hold the place they joined, so its mesh and its crowd last until they left it.
    struct Place {
        std::string name{};
        std::shared_ptr<NavMesh2D> mesh{};
        std::shared_ptr<Crowd2D> crowd{};
        float maxAgentRadius = 0.0F;
    };

    // The part of the world that holds its meshes, which end with it.
    class Part final : public nodes::World::Part {
      public:
        explicit Part(std::shared_ptr<WorldMeshes2D> held) noexcept : meshes(std::move(held)) {}

        [[nodiscard]] const std::shared_ptr<WorldMeshes2D>& getMeshes() const noexcept {
            return meshes;
        }

      private:
        std::shared_ptr<WorldMeshes2D> meshes;
    };

    // An agent that moves slower than this, in units of the world per second, stands.
    static constexpr float kRestingSpeed = 0.5F;

    // Takes the world, which outlives its parts, and its tree of 2D.
    WorldMeshes2D(const nodes::World& owner, const std::shared_ptr<nodes2d::NodeTree2D>& ownerTree) noexcept : world(owner), tree(ownerTree) {}

    WorldMeshes2D(const WorldMeshes2D&) = delete;
    WorldMeshes2D& operator=(const WorldMeshes2D&) = delete;

    // Keeps the mesh under the name with a new crowd, in place of the mesh that the name had, and returns the crowd. Throws `std::invalid_argument` for options out of their range.
    std::shared_ptr<Crowd2D> set(std::string_view name, std::shared_ptr<NavMesh2D> mesh, const Crowd2D::Options& options);
    void remove(std::string_view name);

    // The mesh of the name, or null.
    [[nodiscard]] std::shared_ptr<const Place> find(std::string_view name) const;
    [[nodiscard]] const std::vector<std::shared_ptr<const Place>>& getPlaces() const noexcept {
        return places;
    }

    [[nodiscard]] bool holds(const nodes2d::NodeTree2D& nodes) const noexcept;

    // Steps every crowd unless the world is paused or the pause of the game holds its tree.
    void step(const core::FrameClock& clock, float deltaSeconds, core::JobSystem& jobs);

    // Whether an agent moves or has a way to go while the world runs.
    [[nodiscard]] bool isMoving(const core::FrameClock& clock);

  private:
    [[nodiscard]] bool isRunning(const core::FrameClock& clock) const;
    [[nodiscard]] bool isMoving(const Crowd2D& crowd);

    const nodes::World& world;
    std::weak_ptr<nodes2d::NodeTree2D> tree;
    std::vector<std::shared_ptr<const Place>> places;
    std::vector<float> velocities;
};

} // namespace haylen::navigation2d
