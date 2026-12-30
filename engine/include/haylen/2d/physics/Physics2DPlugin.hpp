#pragma once

#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/physics/BackendRegistry2D.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionCategories2D.hpp"
#include "haylen/2d/physics/WorldSettings2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/DrawerProvider.hpp"
#include "haylen/debug/DrawingsClient.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::nodes {
class Component;
class ComponentType;
class World;
} // namespace haylen::nodes

namespace haylen::physics2d {
class PhysicsWorld2D;
class TreeWorlds2D;
class BodyComponent2D;
class Backends2DService;
class Bodies2DService;
class Characters2DService;
class ForceFields2DService;
class Joints2DService;
class Ragdolls2DService;
class Shapes2DService;
class SoundOcclusions2DService;
class Vehicles2DService;
class Worlds2DService;
} // namespace haylen::physics2d

namespace haylen::physics2d {

// Holds the backends of 2D physics, to which the built-in plugin `haylen.physics2d.box2d` adds `box2d`, and makes the worlds of the app with the settings that the `physics2d` section of `haylen.json` gives every world, whose key `backend` chooses the backend of new worlds by its name. A plugin adds its own backend through `getBackends` in its `start`, which runs after this one, or through the service `haylen.physics2d.Backends2D` of the plugin contract, which this plugin provides with `haylen.physics2d.Shapes2D`, which lends the shapes of bodies to the backends of plugins, and `haylen.physics2d.Worlds2D`, which hands plugins the worlds it makes with their step hooks and helpers, while `haylen.physics2d.Bodies2D`, `haylen.physics2d.Joints2D`, `haylen.physics2d.Vehicles2D`, `haylen.physics2d.Ragdolls2D` and `haylen.physics2d.Characters2D` hand them what the worlds hold. It keeps the physics world of each `nodes::World` that asks for one, and registers the `body2d` component type of 2D nodes, which builds in the physics world of the world of its tree. It draws the bodies, shapes, joints and contacts of every live world for the `physics2d` debug drawing, which it adds to `haylen.debug.Drawings` while that service runs.
class Physics2DPlugin final : public core::Plugin, public debug::DrawerProvider {
  public:
    static constexpr std::string_view kDrawing = "physics2d";
    static constexpr std::string_view kSection = "physics2d";

    // Worlds step on at most this many threads unless their settings ask for more, because the solver gains little from more workers and slow cores hold it back.
    static constexpr int kDefaultThreads = 4;

    static constexpr std::string_view kService = "haylen.physics2d.Physics2D";

    // The key of the part of a `nodes::World` that holds its physics world.
    static constexpr std::string_view kWorldPart = "haylen.physics2d";

    Physics2DPlugin();
    ~Physics2DPlugin() override;
    Physics2DPlugin(const Physics2DPlugin&) = delete;
    Physics2DPlugin& operator=(const Physics2DPlugin&) = delete;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    [[nodiscard]] BackendRegistry2D& getBackends() noexcept {
        return backends;
    }

    // The settings of `haylen.json` that every world starts from, with as many threads as the workers of the engine, up to `kDefaultThreads`, unless the section names them.
    [[nodiscard]] const WorldSettings2D& getDefaultSettings() const noexcept {
        return defaults;
    }

    // The names of the collision categories of `physics2d.categories` in `haylen.json`.
    [[nodiscard]] const CollisionCategories2D& getCategories() const noexcept {
        return categories;
    }

    // The physics world of a world of nodes, which the plugin makes the first time it is asked for, and again once it was removed, with the settings of `getDefaultSettings` and the selected backend.
    [[nodiscard]] std::shared_ptr<PhysicsWorld2D> getWorld(nodes::World& world);

    // Makes the physics world of a world of nodes with the settings and the selected backend, or a backend of `getBackends`, on the job system of the engine, in place of the one it had, which it destroys. The 2D tree of the world takes it, so the physics components of the tree, such as its bodies, build in it, the debug drawing shows it, and its awake bodies ask for the frames of an app that redraws on change. It ends with the world. Throws as `PhysicsWorld2D` does, and `std::logic_error` for a destroyed world.
    std::shared_ptr<PhysicsWorld2D> createWorld(nodes::World& world, const WorldSettings2D& settings);
    std::shared_ptr<PhysicsWorld2D> createWorld(nodes::World& world, const WorldSettings2D& settings, std::shared_ptr<Backend2D> backend);

    // The physics world of a world of nodes while it is not destroyed, or null.
    [[nodiscard]] std::shared_ptr<PhysicsWorld2D> findWorld(const nodes::World& world) const;

    // The `body2d` component type, a rigid body whose dynamic body moves its node, and the body that a component of it built, or nothing while it waits for a world or for its node to turn on. Throws `std::invalid_argument` for a component of another type, and as `nodes::Component` does once its node is gone.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getBodyType() const noexcept;
    [[nodiscard]] std::optional<Body2D> findBody(const nodes::Component& component) const;

    // The node whose `body2d` component built the body, such as of the body that a ray hit, or no node for a body that the app added itself and for one that is gone.
    [[nodiscard]] nodes2d::Node2D findNode(const Body2D& body) const;

  private:
    // Whether a world has awake bodies, which move at its next step.
    [[nodiscard]] bool isMoving() const;

    // Worlds draw in world and render target canvases, whose units are the units of the worlds.
    void draw(debug::DebugDrawClient target) override;
    void noteUndrawn(const PhysicsWorld2D& world);

    // Drops the worlds that are gone or destroyed.
    void pruneWorlds();

    core::JobSystem* jobs = nullptr;
    BackendRegistry2D backends;
    std::unique_ptr<Shapes2DService> shapes;
    std::unique_ptr<Worlds2DService> worldsService;
    std::unique_ptr<Bodies2DService> bodiesService;
    std::unique_ptr<Joints2DService> jointsService;
    std::unique_ptr<Vehicles2DService> vehiclesService;
    std::unique_ptr<Ragdolls2DService> ragdollsService;
    std::unique_ptr<ForceFields2DService> forceFieldsService;
    std::unique_ptr<SoundOcclusions2DService> soundOcclusionsService;
    std::unique_ptr<Characters2DService> charactersService;
    std::unique_ptr<Backends2DService> backendsService;
    WorldSettings2D defaults;
    CollisionCategories2D categories;
    std::vector<std::weak_ptr<PhysicsWorld2D>> worlds;
    std::shared_ptr<TreeWorlds2D> treeWorlds;
    std::shared_ptr<BodyComponent2D> body;
    HaylenObject lifetimesObject{};
    HaylenObject nodesObject{};
    HaylenObject drawingsObject{};
    bool undrawnNoted = false;
};

} // namespace haylen::physics2d
