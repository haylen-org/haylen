#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "3d/navigation/TreeMeshes3D.hpp"
#include "3d/navigation/WorldMeshes3D.hpp"
#include "haylen/3d/navigation/NavObstacle3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::navigation3d {

// The `obstacle3d` component type of 3D nodes: a shape at its node that carves every navigation mesh of the world of its tree that was baked with `obstacles`, follows the node as it moves and stands while the node is on.
class ObstacleComponent3D final : public nodes::ComponentType {
  public:
    // An obstacle as its properties set it, with the meanings of `NavObstacle3D`, and how far its edge travels before the meshes carve it at its new place, in meters.
    struct Settings {
        NavObstacle3D::Shape shape = NavObstacle3D::Shape::Cylinder;
        float radius = 0.5F;
        float height = 2.0F;
        math::Vec3 halfExtents{0.5F, 1.0F, 0.5F};
        float moveThreshold = 0.1F;

        static void describe(core::TypeBuilder<Settings>& type);
    };

    // The obstacle in one mesh.
    struct Carving {
        std::shared_ptr<const WorldMeshes3D::Place> place{};
        std::uint32_t id = 0;
    };

    // One obstacle: its node, its settings, the shape that the meshes hold, as it lies in the tree, or nothing while they hold none, and the meshes it carves.
    struct Obstacle {
        nodes3d::Node3D node{};
        Settings settings{};
        std::optional<NavObstacle3D> carved{};
        std::vector<Carving> carvings{};
        bool changed = false;
    };

    class Pool final : public nodes::ComponentPool {
      public:
        Pool(const ObstacleComponent3D& obstacleType, nodes3d::NodeTree3D& owner);
        ~Pool() override;

        Pool(const Pool&) = delete;
        Pool& operator=(const Pool&) = delete;

        [[nodiscard]] std::size_t size() const noexcept override {
            return obstacles.size();
        }
        void add(const nodes::Node& node) override;
        void remove(std::size_t index) override;
        [[nodiscard]] void* getValues(std::size_t index) noexcept override {
            return &obstacles[index].settings;
        }
        [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
            return &obstacles[index].settings;
        }

        // Throws `std::invalid_argument` for sizes that are not finite numbers above zero.
        void apply(std::size_t index) override;
        void run(nodes::Phase phase, const Batch& batch) override;

      private:
        std::shared_ptr<const TreeMeshes3D> meshes;
        nodes3d::NodeTree3D& tree;
        std::vector<Obstacle> obstacles;
        core::Connection shifted;
    };

    // Registers the values of an obstacle in the types of the engine.
    ObstacleComponent3D(core::TypeRegistry& types, std::shared_ptr<const TreeMeshes3D> worlds);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "obstacle3d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    static constexpr std::array<nodes::Phase, 1> kPhases{nodes::Phase::Update};
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};

    // The shape at the place and the turn of the node.
    [[nodiscard]] static NavObstacle3D getShape(const Obstacle& obstacle);

    // The shape that the meshes hold as it lies in one of them.
    [[nodiscard]] static NavObstacle3D toMesh(const Obstacle& obstacle, const WorldMeshes3D::Place& place);

    // How far the edge of a shape is from where it was.
    [[nodiscard]] static float getTravel(const NavObstacle3D& from, const NavObstacle3D& to) noexcept;

    // Takes the obstacle out of the meshes that the world does not hold any more, or out of every one without a world.
    static void uncarve(Obstacle& obstacle, const WorldMeshes3D* world);

    // Carves the meshes of the world, those that hold the obstacle already only when it changed or moved. Throws `std::invalid_argument` when none of them takes obstacles.
    static void carve(Obstacle& obstacle, const WorldMeshes3D& world);

    std::shared_ptr<const TreeMeshes3D> meshes;
};

} // namespace haylen::navigation3d
