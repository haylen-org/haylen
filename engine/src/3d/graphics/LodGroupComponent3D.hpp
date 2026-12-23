#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "haylen/3d/graphics/LodGroup3D.hpp"
#include "haylen/3d/graphics/LodGroups3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::graphics3d {

// The `lodGroup3d` component type of 3D nodes: a group of levels of detail of the render world of the tree, whose members are the meshes at its node and below it, each at the `lodGroupLevel` of its own component. A component inside the subtree of another one is a member of that one. The type runs in no phase of the nodes: the meshes of the tree bring the groups up to date before they join them, and a tree at rest costs nothing.
class LodGroupComponent3D final : public nodes::ComponentType {
  public:
    // One component: its node, the options of its group, whose own group comes from the nodes above, and its group in the render world of its tree, once the meshes of the tree brought the groups up to date.
    struct Entry {
        nodes3d::Node3D node{};
        LodGroups3D::Options options{};
        LodGroup3D group{};
        const RenderWorld3D* world = nullptr;

        // The level that the views drew last, or the finest level that the options allow while the component has no group in a render world.
        [[nodiscard]] std::uint32_t getLodLevel() const;

        static void describe(core::TypeBuilder<Entry>& type);
    };

    class Pool;

    // The pools that live, which the type and every pool share, so a pool outlives the plugin that made its type.
    struct Pools {
        std::vector<Pool*> list;
    };

    class Pool final : public nodes::ComponentPool {
      public:
        Pool(const LodGroupComponent3D& groupType, nodes3d::NodeTree3D& owner);
        ~Pool() override;
        Pool(const Pool&) = delete;
        Pool& operator=(const Pool&) = delete;

        [[nodiscard]] std::size_t size() const noexcept override {
            return entries.size();
        }
        void add(const nodes::Node& node) override;
        void remove(std::size_t index) override;
        [[nodiscard]] void* getValues(std::size_t index) noexcept override {
            return &entries[index];
        }
        [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
            return &entries[index];
        }

        // Hands the settings to the group of the component, with the errors of `RenderWorld3D::setLodGroup`, or checks them alone while the group waits for the next `sync`.
        void apply(std::size_t index) override;
        void run(nodes::Phase phase, const Batch& batch) override;

        // Follows the render world of the tree and the nodes that moved, by their slots, and returns whether the groups changed, so every mesh of the tree looks for its group again.
        bool sync(const std::shared_ptr<RenderWorld3D>& world, std::span<const std::uint32_t> moved);

        // The group of the nearest component at the node or above it, or no valid group.
        [[nodiscard]] LodGroup3D find(const nodes3d::Node3D& node) const;

        [[nodiscard]] const nodes3d::NodeTree3D& getTree() const noexcept {
            return tree;
        }

      private:
        void releaseAll();
        void build();

        std::shared_ptr<Pools> pools;
        nodes3d::NodeTree3D& tree;
        std::vector<Entry> entries;
        std::shared_ptr<RenderWorld3D> attached;
        std::unordered_map<std::uint32_t, std::size_t> bySlot;
        bool stale = false;
    };

    // Registers the values of the type in the types of the engine.
    explicit LodGroupComponent3D(core::TypeRegistry& types);

    // The groups of a tree, or null for a tree that never held one.
    [[nodiscard]] Pool* find(const nodes3d::NodeTree3D& tree) const noexcept;

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "lodGroup3d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return {};
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};

    std::shared_ptr<Pools> pools;
};

} // namespace haylen::graphics3d
