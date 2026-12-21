#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string_view>

#include "haylen/3d/physics/BackendRegistry.hpp"
#include "haylen/3d/physics/Body.hpp"
#include "haylen/3d/physics/CollisionCategories.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/SoftBodyShape3D.hpp"
#include "haylen/3d/physics/World.hpp"
#include "haylen/3d/physics/WorldSettings.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LiveObjects.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/DrawerProvider.hpp"
#include "haylen/debug/DrawingsClient.hpp"

namespace haylen::nodes {
class Component;
class ComponentType;
} // namespace haylen::nodes

namespace haylen::nodes3d {
class NodeTree3D;
} // namespace haylen::nodes3d

namespace haylen::physics3d {
class TreeWorlds3D;
class BodyComponent3D;
class VehicleComponent3D;
class VehicleWheelComponent3D;
} // namespace haylen::physics3d

namespace haylen::physics3d {

// Holds the backends of 3D physics, with the built-in `jolt` registered as the selected one, and the settings that the `physics3d` section of `haylen.json` gives every world. A plugin adds its own backend through `getBackends` in its `start`, which runs after this one, and selects it there. It registers the `body3d`, `vehicle3d` and `vehicleWheel3d` component types of 3D nodes, which build in the world that their tree is attached to with `attachTree`. It draws the bodies and joints of every world it made for the `physics3d` debug drawing in every view of 3D, which it adds to `haylen.debug.Drawings` while that service runs.
class Physics3DPlugin final : public core::Plugin, public debug::DrawerProvider {
  public:
    // The world of an owner, which ends with its owner, such as the scene that made it. Blocking it changes nothing, since the app decides when a world steps.
    class OwnedWorld final : public core::Connection::Link {
      public:
        explicit OwnedWorld(const std::shared_ptr<World>& owned);

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override;
        void setBlocked(bool value) override;
        [[nodiscard]] bool isBlocked() const noexcept override;

      private:
        std::weak_ptr<World> world;
        bool blocked = false;
    };

    // Worlds step on at most this many threads unless their settings ask for more.
    static constexpr int kDefaultThreads = 4;

    static constexpr std::string_view kService = "haylen.physics3d.Physics3D";
    static constexpr std::string_view kDrawing = "physics3d";

    // The section of `haylen.json` that the plugin reads before any Lua runs, with the settings that every world starts from.
    static constexpr std::string_view kSection = "physics3d";

    Physics3DPlugin();
    ~Physics3DPlugin() override;
    Physics3DPlugin(const Physics3DPlugin&) = delete;
    Physics3DPlugin& operator=(const Physics3DPlugin&) = delete;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    [[nodiscard]] BackendRegistry& getBackends() noexcept {
        return backends;
    }

    // The settings of `haylen.json` that every world starts from, with as many threads as the workers of the engine, up to `kDefaultThreads`.
    [[nodiscard]] const WorldSettings& getDefaultSettings() const noexcept {
        return defaults;
    }

    // The names of the collision categories of `physics3d.categories` in `haylen.json`.
    [[nodiscard]] const CollisionCategories& getCategories() const noexcept {
        return categories;
    }

    // Makes a world with the selected backend, or with a backend of `getBackends`, on the job system of the engine, which the plugin follows while it lives. Throws as `World` does.
    [[nodiscard]] std::shared_ptr<World> createWorld(const WorldSettings& settings);
    [[nodiscard]] std::shared_ptr<World> createWorld(const WorldSettings& settings, Backend& backend);

    // Makes a shape with the selected backend. Throws as `Backend::createShape` does.
    [[nodiscard]] std::shared_ptr<const CollisionShape3D> createShape(const CollisionShape3D::Settings& settings) const;

    // Makes a shape with the selected backend, or with a backend of `getBackends`, on the task pool, which suits meshes, hulls and heightfields, and hands the shape or the sentence of its failure to the completion on the frame thread.
    using ShapeCompletion = std::function<void(core::JobSystem::Result<std::shared_ptr<const CollisionShape3D>>)>;
    void createShapeAsync(CollisionShape3D::Settings settings, ShapeCompletion completion) const;
    void createShapeAsync(CollisionShape3D::Settings settings, const Backend& backend, ShapeCompletion completion) const;

    // Makes a template of soft bodies with the selected backend at once, or with the selected backend or a backend of `getBackends` on the task pool, which suits a large cloth, and hands the template or the sentence of its failure to the completion on the frame thread. Throws as `Backend::createSoftBodyShape` does.
    [[nodiscard]] std::shared_ptr<const SoftBodyShape3D> createSoftBodyShape(const SoftBodyShape3D::Settings& settings) const;
    using SoftBodyShapeCompletion = std::function<void(core::JobSystem::Result<std::shared_ptr<const SoftBodyShape3D>>)>;
    void createSoftBodyShapeAsync(SoftBodyShape3D::Settings settings, SoftBodyShapeCompletion completion) const;
    void createSoftBodyShapeAsync(SoftBodyShape3D::Settings settings, const Backend& backend, SoftBodyShapeCompletion completion) const;

    // Attaches a tree of 3D nodes to a world, in place of the world it had, so the physics components of the tree, such as its vehicles, build in that world. The attachment ends with the tree, with the world or with `detachTree`.
    void attachTree(const std::shared_ptr<nodes3d::NodeTree3D>& tree, const std::shared_ptr<World>& world);
    void detachTree(const nodes3d::NodeTree3D& tree);

    // The world that the tree is attached to while it lives, or null.
    [[nodiscard]] std::shared_ptr<World> findTreeWorld(const nodes3d::NodeTree3D& tree) const;

    // The `vehicle3d` component type, whose handle is `Vehicle3D`, and the `vehicleWheel3d` type of its wheels.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getVehicleType() const noexcept;
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getVehicleWheelType() const noexcept;

    // The `body3d` component type, a rigid body whose dynamic body moves its node, and the body that a component of it built, or nothing while it waits for a world or for its node to turn on. Throws `std::invalid_argument` for a component of another type, and as `nodes::Component` does once its node is gone.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getBodyType() const noexcept;
    [[nodiscard]] std::optional<Body> findBody(const nodes::Component& component) const;

  private:
    // Whether a world has awake bodies, which move at its next step.
    [[nodiscard]] bool isMoving() const;

    // Worlds draw in the views of 3D, whose units are meters.
    void draw(debug::DebugDrawClient target) override;

    core::Engine* running = nullptr;
    BackendRegistry backends;
    WorldSettings defaults;
    CollisionCategories categories;
    core::LiveObjects<World> worlds;
    std::shared_ptr<TreeWorlds3D> treeWorlds;
    std::shared_ptr<BodyComponent3D> body;
    std::shared_ptr<VehicleWheelComponent3D> vehicleWheel;
    std::shared_ptr<VehicleComponent3D> vehicle;
    HaylenObject drawingsObject{};
    debug::DrawingsClient drawings;
    HaylenHandle drawer = 0;
};

} // namespace haylen::physics3d
