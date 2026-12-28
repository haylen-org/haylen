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
#include "3d/terrain/TerrainChunks3D.hpp"
#include "3d/terrain/TerrainGround3D.hpp"
#include "3d/terrain/TerrainSource3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/terrain/TerrainLod3D.hpp"
#include "haylen/3d/terrain/TerrainSurface3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::graphics3d {
class Graphics3DPlugin;
}

namespace haylen::physics3d {
class Physics3DPlugin;
}

namespace haylen::terrain3d {

// The `terrain3d` component type of 3D nodes: a terrain, or the tiles of a large world, whose first sample lies at the place of its node, drawn in the render world of the world of its tree at the detail that its views need and collided with in the physics world of the tree while the component asks for it.
class TerrainComponent3D final : public nodes::ComponentType {
  public:
    // The values of a terrain: the package paths of its `.terrain3d` file and of its `.material3d` file, empty for the ones that code gives it, how it draws, how its surface blends and tiles its layers, with one number of each list for each layer, and how it collides.
    struct Settings {
        std::string terrain{};
        std::string material{};
        float lodDistance = TerrainLod3D::Options{}.lodDistance;
        std::uint32_t layers = 0xFFFFFFFFU;
        bool castsShadows = true;
        bool visible = true;
        TerrainSurface3D::Options surface{};
        std::vector<float> layerTiles{};
        std::vector<float> layerRoughness{};
        std::vector<float> layerMetallic{};
        std::vector<float> layerNormalStrength{};
        bool collider = false;
        float friction = physics3d::Body3D::kDefaultFriction;
        float restitution = 0.0F;

        static void describe(core::TypeBuilder<Settings>& type);
    };

    // One terrain: its node, its settings, the paths that its ground and its material loaded from, the ground, the material and what they draw and collide with.
    struct Entry {
        nodes3d::Node3D node{};
        Settings settings{};
        std::string loadedTerrain{};
        std::string loadedMaterial{};
        TerrainSource3D source{};
        CopiedAsset3D<Terrain3D> file{};
        graphics3d::Material3D material{};
        std::shared_ptr<TerrainChunks3D> chunks{};
        std::unique_ptr<TerrainGround3D> ground{};
    };

    using Reloads = core::Signal<const std::shared_ptr<Terrain3D>&>;

    // What the pools of the type work with, which lives as long as the plugin runs, where an app that leaves out 3D physics has no plugin of it.
    struct Services {
        TerrainChunks3D::Services drawing;
        assets::Manager& assets;
        const graphics3d::Graphics3DPlugin& graphics;
        const physics3d::Physics3DPlugin* physics = nullptr;

        // Tells the pools of the assets whose files were read again, in development alone.
        std::shared_ptr<Reloads> reloads{};
    };

    class Pool final : public nodes::ComponentPool {
      public:
        Pool(const TerrainComponent3D& terrainType, nodes3d::NodeTree3D& owner);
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

        // Loads the files that the settings name, which throws as the assets of the engine do for a file that does not load.
        void apply(std::size_t index) override;

        // A clone has a ground of its own, so an edit of one never changes the other.
        void copy(std::size_t index, const nodes::Node& node) override;

        // Follows the worlds of the tree and puts the ground of every node that is on at its node. The ground of a node that is off leaves both worlds.
        void run(nodes::Phase phase, const Batch& batch) override;
        [[nodiscard]] bool isAnimating(std::span<const std::uint8_t> active) const override;

        void setSource(std::size_t index, TerrainSource3D value);
        void setMaterial(std::size_t index, graphics3d::Material3D value);

        [[nodiscard]] const Entry& at(std::size_t index) const noexcept {
            return entries[index];
        }

      private:
        // The material of a terrain whose component names none. The ground is an open sheet, so no cap closes its cuts.
        [[nodiscard]] static graphics3d::Material3D makeGround();

        void take(Entry& entry, TerrainSource3D value);
        void refreshLook(Entry& entry) const;
        void release(const Entry& entry) noexcept;

        Services services;
        nodes3d::NodeTree3D& tree;
        std::vector<Entry> entries;
        std::shared_ptr<graphics3d::RenderWorld3D> attached;

        // Moves the ground with the origin of the tree, so its heights answer at the new positions at once, while the worlds move what they hold.
        core::Connection shifted;
        core::ScopedConnection reloaded;
    };

    // Registers the values of a terrain in the types of the engine.
    TerrainComponent3D(core::TypeRegistry& types, const Services& shared);

    // Gives a component of this type its ground or its material, which saving leaves out, and returns the entry of a component. Throw as `nodes::ComponentStore::locate` does, and `std::invalid_argument` for a ground that another component of the tree holds.
    static void setSource(const nodes::Component& component, TerrainSource3D value);
    static void setMaterial(const nodes::Component& component, graphics3d::Material3D value);
    [[nodiscard]] static const Entry& getEntry(const nodes::Component& component);

    // Hands the new contents of an asset to the components that copied it and whose copy the app left as it was.
    void tellReload(const std::shared_ptr<Terrain3D>& terrain) const;

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "terrain3d";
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

    // The surface of the settings with the look of each layer that their lists describe. Throws `std::invalid_argument` as `TerrainSurface3D` does.
    [[nodiscard]] static TerrainSurface3D::Options makeSurface(const Settings& settings);

    // Refuses values that the terrain cannot draw or collide with, before it takes any of them.
    static void check(const Settings& settings, bool collides);

    Services services;
};

} // namespace haylen::terrain3d
