#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "3d/graphics/MeshComponent3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::graphics3d {

// The `environment3d` component type of 3D nodes: it gives the render world of the world of its tree the environment that `setEnvironment` gave it, while its node is on, after the scenes update. The first component of a tree that is on and holds an environment wins, so a scene switches its sky by turning nodes on and off, and the turn of its node around the up axis adds to the rotation of the sky through the environment rotation of the world, so a sky turns with the node that holds it without a bake. A tree whose components all go off or leave takes the environment of its world away again.
class EnvironmentComponent3D final : public nodes::ComponentType {
  public:
    // A component holds no values of its own, since the environment is the value that it shares with every world and camera that holds it.
    struct Settings {
        static void describe(core::TypeBuilder<Settings>& type);
    };

    // One component: its node, its values and the environment that `setEnvironment` gave it.
    struct Entry {
        nodes3d::Node3D node{};
        Settings settings{};
        std::optional<lighting3d::Environment3D> environment{};
    };

    class Pool final : public nodes::ComponentPool {
      public:
        Pool(const EnvironmentComponent3D& environmentType, nodes3d::NodeTree3D& owner);
        ~Pool() override;
        Pool(const Pool&) = delete;
        Pool& operator=(const Pool&) = delete;

        [[nodiscard]] std::size_t size() const noexcept override {
            return entries.size();
        }
        void add(const nodes::Node& node) override;
        void remove(std::size_t index) override;
        [[nodiscard]] void* getValues(std::size_t index) noexcept override {
            return &entries[index].settings;
        }
        [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
            return &entries[index].settings;
        }
        void copy(std::size_t index, const nodes::Node& node) override;

        // Gives the render world of the tree the environment of the first component that is on and holds one, with the turn of its node.
        void run(nodes::Phase phase, const Batch& batch) override;

        void setEnvironment(std::size_t index, std::optional<lighting3d::Environment3D> environment);
        [[nodiscard]] const std::optional<lighting3d::Environment3D>& getEnvironment(std::size_t index) const noexcept {
            return entries[index].environment;
        }

      private:
        void release();

        std::shared_ptr<const MeshComponent3D> meshes;
        nodes3d::NodeTree3D& tree;
        std::vector<Entry> entries;
        std::weak_ptr<RenderWorld3D> held;
    };

    // Registers the values of the type in the types of the engine. The type finds the render world of a tree through the attachments of the type of meshes.
    EnvironmentComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType);

    // Gives a component of this type its environment, or none, which reaches its world at the next run of the phase. Throws as `nodes::ComponentStore::locate` does.
    static void setEnvironment(const nodes::Component& component, std::optional<lighting3d::Environment3D> environment);
    [[nodiscard]] static std::optional<lighting3d::Environment3D> getEnvironment(const nodes::Component& component);

    // The turn of a rotation around the up axis in radians, the angle of its twist around that axis.
    [[nodiscard]] static float getTurn(const math::Quat& rotation) noexcept;

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "environment3d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};
    static constexpr std::array<nodes::Phase, 1> kPhases{nodes::Phase::LateUpdate};

    std::shared_ptr<const MeshComponent3D> meshes;
};

} // namespace haylen::graphics3d
