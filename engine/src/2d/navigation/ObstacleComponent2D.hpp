#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "2d/navigation/TreeMeshes2D.hpp"
#include "2d/navigation/WorldMeshes2D.hpp"
#include "haylen/2d/navigation/NavObstacle2D.hpp"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::navigation2d {

// The `obstacle2d` component type of 2D nodes: a shape at its node that carves every navigation mesh of the world of its tree that takes obstacles, follows the node as it moves and stands while the node is on.
class ObstacleComponent2D final : public nodes::ComponentType {
  public:
    // An obstacle as its properties set it, with the meanings of `NavObstacle2D`, and how far its edge travels before the meshes carve it at its new place, in units of the world.
    struct Settings {
        NavObstacle2D::Shape shape = NavObstacle2D::Shape::Circle;
        float radius = 16.0F;
        math::Vec2 halfExtents{16.0F, 16.0F};
        std::vector<math::Vec2> points{};
        float moveThreshold = 4.0F;

        static void describe(core::TypeBuilder<Settings>& type);
    };

    // The obstacle in one mesh.
    struct Carving {
        std::shared_ptr<const WorldMeshes2D::Place> place{};
        std::uint32_t id = 0;
    };

    // One obstacle: its node, its settings, the shape that the meshes hold, or nothing while they hold none, and the meshes it carves.
    struct Obstacle {
        nodes2d::Node2D node{};
        Settings settings{};
        std::optional<NavObstacle2D> carved{};
        std::vector<Carving> carvings{};
        bool changed = false;
    };

    class Pool final : public nodes::ComponentPool {
      public:
        Pool(const ObstacleComponent2D& obstacleType, nodes2d::NodeTree2D& owner);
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

        // Throws `std::invalid_argument` as `NavObstacle2D::validate` does, and for a threshold that is no finite number above zero.
        void apply(std::size_t index) override;
        void run(nodes::Phase phase, const Batch& batch) override;

      private:
        std::shared_ptr<const TreeMeshes2D> meshes;
        nodes2d::NodeTree2D& tree;
        std::vector<Obstacle> obstacles;
    };

    // Registers the values of an obstacle in the types of the engine.
    ObstacleComponent2D(core::TypeRegistry& types, std::shared_ptr<const TreeMeshes2D> worlds);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "obstacle2d";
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
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::TwoD};

    // The shape of the settings at a place.
    [[nodiscard]] static NavObstacle2D getShape(const Settings& settings, math::Vec2 position, float rotation);

    // How far the edge of a shape travels to another place.
    [[nodiscard]] static float getTravel(const NavObstacle2D& from, math::Vec2 position, float rotation) noexcept;

    // Takes the obstacle out of the meshes that the world does not hold any more, or out of every one without a world.
    static void uncarve(Obstacle& obstacle, const WorldMeshes2D* world);

    // Carves the meshes of the world, those that hold the obstacle already only when it changed or moved. Throws `std::invalid_argument` when none of them takes obstacles.
    static void carve(Obstacle& obstacle, const WorldMeshes2D& world);

    std::shared_ptr<const TreeMeshes2D> meshes;
};

} // namespace haylen::navigation2d
