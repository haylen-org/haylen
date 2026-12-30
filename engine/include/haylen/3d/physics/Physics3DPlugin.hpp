#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string_view>

#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/physics/BackendRegistry3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionCategories3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/SoftBodyShape3D.hpp"
#include "haylen/3d/physics/WorldSettings3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/LiveObjects.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/DrawerProvider.hpp"
#include "haylen/debug/DrawingsClient.hpp"

namespace haylen::nodes {
class Component;
class ComponentType;
class World;
} // namespace haylen::nodes

namespace haylen::nodes3d {
class NodeTree3D;
} // namespace haylen::nodes3d

namespace haylen::physics3d {
class PhysicsGround3D;
class TreeWorlds3D;
class Backends3DService;
class Bodies3DService;
class Characters3DService;
class ForceFields3DService;
class Joints3DService;
class Ragdolls3DService;
class Shapes3DService;
class SoundOcclusions3DService;
class Vehicles3DService;
class Worlds3DService;
class BodyComponent3D;
class VehicleComponent3D;
class VehicleWheelComponent3D;
} // namespace haylen::physics3d

namespace haylen::physics3d {

// Holds the backends of 3D physics, to which the built-in plugin `haylen.physics3d.jolt` adds `jolt`, the selected one unless a plugin selects another or the key `backend` of the `physics3d` section of `haylen.json` chooses one by its name, and the settings that the section gives every world. A plugin adds its own backend through `getBackends` in its `start`, which runs after this one, and selects it there, or through the service `haylen.physics3d.Backends3D` of the plugin contract, which this plugin provides with `haylen.physics3d.Worlds3D`, which hands plugins the worlds it makes with their step hooks. It registers the `body3d`, `vehicle3d` and `vehicleWheel3d` component types of 3D nodes, which build in the physics world of the world of their tree. It keeps the physics world of each `nodes::World` that asks for one. It provides the ground of skeleton modifiers, the source-only service `haylen.animation3d.Ground3D`, from the bodies of the physics world of each tree. It draws the bodies and joints of every physics world it made for the `physics3d` debug drawing in every view of 3D, which it adds to `haylen.debug.Drawings` while that service runs.
class Physics3DPlugin final : public core::Plugin, public debug::DrawerProvider {
  public:
    // Worlds step on at most this many threads unless their settings ask for more.
    static constexpr int kDefaultThreads = 4;

    static constexpr std::string_view kService = "haylen.physics3d.Physics3D";
    static constexpr std::string_view kDrawing = "physics3d";

    // The key of the part of a `nodes::World` that holds its physics world.
    static constexpr std::string_view kWorldPart = "haylen.physics3d";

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

    [[nodiscard]] BackendRegistry3D& getBackends() noexcept {
        return backends;
    }

    // The settings of `haylen.json` that every world starts from, with as many threads as the workers of the engine, up to `kDefaultThreads`.
    [[nodiscard]] const WorldSettings3D& getDefaultSettings() const noexcept {
        return defaults;
    }

    // The names of the collision categories of `physics3d.categories` in `haylen.json`.
    [[nodiscard]] const CollisionCategories3D& getCategories() const noexcept {
        return categories;
    }

    // The physics world of a world of nodes, which the plugin makes the first time it is asked for, and again once it was removed, with the settings of `getDefaultSettings` and the selected backend.
    [[nodiscard]] std::shared_ptr<PhysicsWorld3D> getWorld(nodes::World& world);

    // Makes the physics world of a world of nodes with the settings and the selected backend, or a backend of `getBackends`, on the job system of the engine, in place of the one it had, which it destroys. The 3D tree of the world takes it, so the physics components of the tree, such as its bodies and vehicles, build in it, and the debug drawing shows it. It ends with the world. Throws as `PhysicsWorld3D` does, and `std::logic_error` for a destroyed world.
    std::shared_ptr<PhysicsWorld3D> createWorld(nodes::World& world, const WorldSettings3D& settings);
    std::shared_ptr<PhysicsWorld3D> createWorld(nodes::World& world, const WorldSettings3D& settings, std::shared_ptr<Backend3D> backend);

    // The physics world of a world of nodes while it is not destroyed, or null.
    [[nodiscard]] std::shared_ptr<PhysicsWorld3D> findWorld(const nodes::World& world) const;

    // Makes a shape with the selected backend, on the frame thread, which alone may ask which backend is selected. A decoder or a job, which runs on a worker, takes the backend there first with `getBackends().getSelected()`, holds it and calls its `Backend3D::createShape`, which is safe on any thread. Throws as that does.
    [[nodiscard]] std::shared_ptr<const CollisionShape3D> createShape(const CollisionShape3D::Settings& settings) const;

    // Makes a shape with the selected backend, or with a backend of `getBackends`, on the task pool, which suits meshes, hulls and heightfields, and hands the shape or the sentence of its failure to the completion on the frame thread, unless the owner ended by then.
    using ShapeCompletion = std::function<void(core::Result<std::shared_ptr<const CollisionShape3D>>)>;
    void createShapeAsync(CollisionShape3D::Settings settings, ShapeCompletion completion, core::Lifetime owner = {}) const;
    void createShapeAsync(CollisionShape3D::Settings settings, const Backend3D& backend, ShapeCompletion completion, core::Lifetime owner = {}) const;

    // Makes a template of soft bodies with the selected backend at once, on the frame thread as `createShape` does, or with the selected backend or a backend of `getBackends` on the task pool, which suits a large cloth, and hands the template or the sentence of its failure to the completion on the frame thread, unless the owner ended by then. Throws as `Backend3D::createSoftBodyShape` does.
    [[nodiscard]] std::shared_ptr<const SoftBodyShape3D> createSoftBodyShape(const SoftBodyShape3D::Settings& settings) const;
    using SoftBodyShapeCompletion = std::function<void(core::Result<std::shared_ptr<const SoftBodyShape3D>>)>;
    void createSoftBodyShapeAsync(SoftBodyShape3D::Settings settings, SoftBodyShapeCompletion completion, core::Lifetime owner = {}) const;
    void createSoftBodyShapeAsync(SoftBodyShape3D::Settings settings, const Backend3D& backend, SoftBodyShapeCompletion completion, core::Lifetime owner = {}) const;

    // The physics world of the world of the tree while it lives, or null.
    [[nodiscard]] std::shared_ptr<PhysicsWorld3D> findTreeWorld(const nodes3d::NodeTree3D& tree) const;

    // The `vehicle3d` component type, whose handle is `Vehicle3D`, and the `vehicleWheel3d` type of its wheels.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getVehicleType() const noexcept;
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getVehicleWheelType() const noexcept;

    // The `body3d` component type, a rigid body whose dynamic body moves its node, and the body that a component of it built, or nothing while it waits for a world or for its node to turn on. Throws `std::invalid_argument` for a component of another type, and as `nodes::Component` does once its node is gone.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getBodyType() const noexcept;
    [[nodiscard]] std::optional<Body3D> findBody(const nodes::Component& component) const;

    // The node whose `body3d` or `vehicle3d` component built the body, such as of the body that a ray hit, or no node for a body that the app added itself and for one that is gone.
    [[nodiscard]] nodes3d::Node3D findNode(const Body3D& body) const;

  private:
    // Whether a world has awake bodies, which move at its next step.
    [[nodiscard]] bool isMoving() const;

    // Chooses the backend that `physics3d.backend` of `haylen.json` names. Throws `std::invalid_argument` for a value that is no name.
    void readBackend(const core::JsonReader& section);

    // Worlds draw in the views of 3D, whose units are meters.
    void draw(debug::DebugDrawClient target) override;
    void noteUndrawn(const PhysicsWorld3D& world);

    core::Engine* running = nullptr;
    BackendRegistry3D backends;
    std::unique_ptr<Shapes3DService> shapesService;
    std::unique_ptr<Worlds3DService> worldsService;
    std::unique_ptr<Bodies3DService> bodiesService;
    std::unique_ptr<Joints3DService> jointsService;
    std::unique_ptr<Vehicles3DService> vehiclesService;
    std::unique_ptr<Ragdolls3DService> ragdollsService;
    std::unique_ptr<ForceFields3DService> forceFieldsService;
    std::unique_ptr<SoundOcclusions3DService> soundOcclusionsService;
    std::unique_ptr<Characters3DService> charactersService;
    std::unique_ptr<Backends3DService> backendsService;
    WorldSettings3D defaults;
    CollisionCategories3D categories;
    core::LiveObjects<PhysicsWorld3D> worlds;
    std::shared_ptr<TreeWorlds3D> treeWorlds;
    std::unique_ptr<PhysicsGround3D> ground;
    std::shared_ptr<BodyComponent3D> body;
    std::shared_ptr<VehicleWheelComponent3D> vehicleWheel;
    std::shared_ptr<VehicleComponent3D> vehicle;
    HaylenObject nodesObject{};
    HaylenObject drawingsObject{};
    bool undrawnNoted = false;
};

} // namespace haylen::physics3d
