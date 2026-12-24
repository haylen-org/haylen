#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "3d/terrain/CopiedAsset3D.hpp"
#include "3d/terrain/TileMapBatches3D.hpp"
#include "3d/terrain/TileMapColliders3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/terrain/TileMap3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::assets {
class Manager;
}

namespace haylen::graphics3d {
class Graphics3DPlugin;
}

namespace haylen::physics3d {
class Physics3DPlugin;
class PhysicsWorld3D;
} // namespace haylen::physics3d

namespace haylen::terrain3d {

// The `tileMap3d` component type of 3D nodes: a tile map that lies at its node with its rotation and its scale, drawn in the render world of the world of its tree and collided with in the physics world of the tree, where the tiles of its tileset collide.
class TileMapComponent3D final : public nodes::ComponentType {
  public:
    // The package path of the `.tilemap3d` file, empty for a map that code gives, how it draws and whether it collides.
    struct Settings {
        std::string map{};
        std::uint32_t layers = 0xFFFFFFFFU;
        bool castsShadows = true;
        bool visible = true;
        bool collider = true;

        static void describe(core::TypeBuilder<Settings>& type);
    };

    struct Entry {
        nodes3d::Node3D node{};
        Settings settings{};
        std::string loadedMap{};
        std::shared_ptr<TileMap3D> map{};
        CopiedAsset3D<TileMap3D> file{};
        std::shared_ptr<TileMapBatches3D> batches{};
        std::unique_ptr<TileMapColliders3D> colliders{};
    };

    using Reloads = core::Signal<const std::shared_ptr<TileMap3D>&>;

    // What the pools of the type work with, which lives as long as the plugin runs, where an app that leaves out 3D physics has no plugin of it.
    struct Services {
        assets::Manager& assets;
        const graphics3d::Graphics3DPlugin& graphics;
        const physics3d::Physics3DPlugin* physics = nullptr;

        // Tells the pools of the assets whose files were read again, in development alone.
        std::shared_ptr<Reloads> reloads{};
    };

    class Pool final : public nodes::ComponentPool {
      public:
        Pool(const TileMapComponent3D& mapType, nodes3d::NodeTree3D& owner);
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

        // Loads the file that the settings name, which throws as the assets of the engine do for a file that does not load.
        void apply(std::size_t index) override;

        // A clone has cells of its own over the same tileset, so an edit of one map never changes the other.
        void copy(std::size_t index, const nodes::Node& node) override;

        // Follows the worlds of the tree and puts the map of every node that is on at its node. The map of a node that is off leaves both worlds.
        void run(nodes::Phase phase, const Batch& batch) override;

        void setMap(std::size_t index, std::shared_ptr<TileMap3D> value);

        [[nodiscard]] const Entry& at(std::size_t index) const noexcept {
            return entries[index];
        }

      private:
        static void take(Entry& entry, std::shared_ptr<TileMap3D> value);
        void release(const Entry& entry) noexcept;

        // The physics world of the tree, or nothing while it has none and in an app without 3D physics.
        [[nodiscard]] std::shared_ptr<physics3d::PhysicsWorld3D> findPhysics() const;

        Services services;
        nodes3d::NodeTree3D& tree;
        std::vector<Entry> entries;
        std::shared_ptr<graphics3d::RenderWorld3D> attached;

        // Moves the maps with the origin of the tree, so their cells answer at the new positions at once, while the worlds move what they hold.
        core::Connection shifted;
        core::ScopedConnection reloaded;
    };

    // Registers the values of a tile map in the types of the engine.
    TileMapComponent3D(core::TypeRegistry& types, const Services& shared);

    // Gives a component of this type its map, which saving leaves out, and returns the entry of a component. Throw as `nodes::ComponentStore::locate` does, and `std::invalid_argument` for a map that another component of the tree holds.
    static void setMap(const nodes::Component& component, std::shared_ptr<TileMap3D> value);
    [[nodiscard]] static const Entry& getEntry(const nodes::Component& component);

    // Hands the new contents of an asset to the components that copied it and whose copy the app left as it was.
    void tellReload(const std::shared_ptr<TileMap3D>& map) const;

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "tileMap3d";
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
    static constexpr std::array<nodes::Phase, 1> kPhases{nodes::Phase::AfterTransforms};

    [[nodiscard]] static Pool& poolOf(const nodes::Component& component, std::size_t& index);

    Services services;
};

} // namespace haylen::terrain3d
