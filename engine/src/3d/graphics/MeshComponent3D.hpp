#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::graphics3d {

// The `mesh3d` component type of 3D nodes: an instance of a mesh with its materials in the render world that the tree is attached to, at the world transform of its node. The type runs in no phase of the nodes: before each frame draws, `sync` places only the instances of the nodes whose world state changed since, so a tree at rest costs nothing however many meshes it holds. It places its instances for the pick of the debug tools as the transforms of their nodes, which the app edits.
class MeshComponent3D final : public nodes::ComponentType, public Renderer3D::PickSource {
  public:
    // The values of an instance that a component sets, with the meanings of `RenderWorld3D::InstanceOptions`. An instance shows while its component is visible and its node is visible in the hierarchy.
    struct Settings {
        math::Color tint = math::Color::white();
        std::uint32_t layers = 0xFFFFFFFFU;
        bool castsShadows = true;
        bool visible = true;
        float lodBias = 1.0F;

        static void describe(core::TypeBuilder<Settings>& type);

        friend bool operator==(const Settings&, const Settings&) = default;
    };

    // One mesh: its node, its settings, the mesh and materials that `setMesh` gave it, and its instance in the render world of its tree.
    struct Entry {
        nodes3d::Node3D node{};
        Settings settings{};
        Mesh3D mesh{};
        std::vector<Material3D> materials{};
        std::optional<MeshInstance3D> instance{};
        bool pending = false;
    };

    class Pool;

    // The render worlds of the trees and the pools that live, which the type and every pool share, so a pool outlives the plugin that made its type.
    struct Attachments {
        struct Link {
            std::weak_ptr<nodes3d::NodeTree3D> tree;
            std::weak_ptr<RenderWorld3D> world;
        };

        std::vector<Link> links;
        std::vector<Pool*> pools;

        [[nodiscard]] std::shared_ptr<RenderWorld3D> find(const nodes3d::NodeTree3D& tree) const;
    };

    class Pool final : public nodes::ComponentPool {
      public:
        Pool(const MeshComponent3D& meshType, nodes3d::NodeTree3D& owner);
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

        // Hands the settings to the instance of the component, with the errors of the setters of `RenderWorld3D`.
        void apply(std::size_t index) override;
        void copy(std::size_t index, const nodes::Node& node) override;
        void run(Phase phase, const Batch& batch) override;

        // Gives the component its mesh and materials, which its instance shows from the next `sync`. Throws `std::invalid_argument` for an invalid mesh, no material or an invalid material.
        void setMesh(std::size_t index, Mesh3D mesh, std::vector<Material3D> materials);

        // Follows the render world of the tree, adds the instances that wait and places those of the nodes that moved.
        void sync();

        // The node whose mesh shows as the instance of the world, or nothing when no node of the tree holds it.
        [[nodiscard]] std::optional<nodes3d::Node3D> findNode(const RenderWorld3D& world, MeshInstance3D instance) const;

        [[nodiscard]] const Entry& at(std::size_t index) const noexcept {
            return entries[index];
        }

      private:
        void releaseAll();
        void release(Entry& entry);
        void build(Entry& entry);
        void show(const Entry& entry);
        void wait(std::size_t index);

        std::shared_ptr<Attachments> attachments;
        nodes3d::NodeTree3D& tree;
        std::vector<Entry> entries;
        std::shared_ptr<RenderWorld3D> attached;
        std::unordered_map<std::uint32_t, std::size_t> bySlot;
        std::vector<std::size_t> pending;
        std::vector<std::uint32_t> moved;
    };

    // Registers the values of a mesh in the types of the engine.
    explicit MeshComponent3D(core::TypeRegistry& types);

    // Attaches a tree to a render world, in place of the world it had, so the meshes of the tree show in that world. The attachment ends with the tree, with the world or with `detach`.
    void attach(const std::shared_ptr<nodes3d::NodeTree3D>& tree, const std::shared_ptr<RenderWorld3D>& world);
    void detach(const nodes3d::NodeTree3D& tree);
    [[nodiscard]] std::shared_ptr<RenderWorld3D> find(const nodes3d::NodeTree3D& tree) const;

    // Places the instances of every tree, which the 3D graphics plugin runs before each frame draws.
    void sync();

    // The node whose mesh shows as the instance of the world, or nothing when no node holds it.
    [[nodiscard]] std::optional<nodes3d::Node3D> findNode(const RenderWorld3D& world, MeshInstance3D instance) const;

    // Places an instance of a node at the transform of the node in the space that its parent and what it inherits make, which the app edits as its position, rotation and scale.
    bool place(const RenderWorld3D& world, MeshInstance3D instance, debug::Picking::Placement3D& placement) const override;

    // Gives a component of this type its mesh and materials, as `Pool::setMesh` does. Throws as `nodes::ComponentStore::locate` does.
    static void setMesh(const nodes::Component& component, Mesh3D mesh, std::vector<Material3D> materials);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "mesh3d";
    }
    [[nodiscard]] std::span<const Phase> getPhases() const noexcept override {
        return {};
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};

    std::shared_ptr<Attachments> attachments;
};

} // namespace haylen::graphics3d
