#pragma once

#include <array>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/3d/navigation/BackendRegistry3D.hpp"
#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/3d/navigation/NavVolume3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/LiveObjects.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/DrawerProvider.hpp"
#include "haylen/debug/DrawingsClient.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/World.hpp"

namespace haylen::core {
class FrameClock;
}

namespace haylen::navigation3d {

class AgentComponent3D;
class Agents3DService;
class Backends3DService;
class NavMeshes3DService;
class ObstacleComponent3D;
class TreeMeshes3D;
class WorldMeshes3D;

// Holds the backends of 3D navigation, to which the built-in plugin `haylen.navigation3d.recast` adds `recast`, the selected one unless a plugin selects another or the key `backend` of the `navigation3d` section of `haylen.json` chooses one by its name. A plugin adds its own backend through `getBackends` in its `start`, which runs after this one, and selects it there, or through the registry `haylen.navigation3d.Backends3D` of the plugin contract, which lends the backends of the engine to the plugins that wrap them. Registers the `navMesh3d` asset type for `.navmesh` files, which the selected backend checks and assembles on a worker thread. It follows the navigation meshes and crowds that the app holds, starts the rebuilds of the tiles of the meshes at the start of every frame on the task pool, so an app that redraws on change draws while a tile waits, keeps the meshes of the worlds of nodes with the crowds of their agents, which it steps in every frame, registers the component types `agent3d` and `obstacle3d` of 3D nodes, and draws the meshes, the volumes and the agents of the crowds for the `navigation3d` debug drawing in every view of 3D, which it adds to `haylen.debug.Drawings` while that service runs.
class Navigation3DPlugin final : public core::Plugin, public debug::DrawerProvider {
  public:
    static constexpr std::string_view kService = "haylen.navigation3d.Navigation3D";
    static constexpr std::string_view kDrawing = "navigation3d";
    static constexpr std::string_view kSection = "navigation3d";
    static constexpr std::array<std::string_view, 1> kSectionKeys{"backend"};

    // The key of the part of a world of nodes that holds its meshes.
    static constexpr std::string_view kWorldPart = "haylen.navigation3d";

    Navigation3DPlugin();
    ~Navigation3DPlugin() override;

    Navigation3DPlugin(const Navigation3DPlugin&) = delete;
    Navigation3DPlugin& operator=(const Navigation3DPlugin&) = delete;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& context);
    void stepCrowds(core::Engine& engine, const core::Plugin::StageContext& context);
    void stop(core::Engine& engine) override;

    [[nodiscard]] BackendRegistry3D& getBackends() noexcept {
        return backends;
    }

    // Gives the world of nodes a mesh that its `agent3d` components walk and its `obstacle3d` components carve, in place of the mesh that the name had, and returns the crowd of its agents, which steps while the world runs. The plugin follows the mesh, so the tiles that obstacles, links and new geometry change rebuild while the app runs. A world holds a mesh for each size of agent under a name of its own, and an agent without a name walks the one without a name. The zero of the mesh stands at `origin`, a place in the world, or at the origin that the tree of the world has now without one, and stays there as the origin of the tree moves. A null mesh takes the one of the name out of the world and returns null. Throws `std::invalid_argument` for options out of their range.
    std::shared_ptr<Crowd3D> setMesh(nodes::World& world, std::shared_ptr<NavMesh3D> mesh, std::string_view name = {}, const Crowd3D::Options& options = Crowd3D::kDefaultOptions, const std::optional<math::DVec3>& origin = {});

    // The mesh of the name in the world and the crowd of its agents, or null.
    [[nodiscard]] std::shared_ptr<NavMesh3D> findMesh(const nodes::World& world, std::string_view name = {}) const;
    [[nodiscard]] std::shared_ptr<Crowd3D> findCrowd(const nodes::World& world, std::string_view name = {}) const;

    // The place in the world that the zero of the mesh of the name stands for, or nothing. A point of the mesh or of its crowd lies there plus the point.
    [[nodiscard]] std::optional<math::DVec3> findMeshOrigin(const nodes::World& world, std::string_view name = {}) const;

    // The component types `agent3d`, whose components `Agent3D` handles, and `obstacle3d`.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getAgentType() const noexcept;
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getObstacleType() const noexcept;

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    // Follows a mesh, a volume or a crowd for as long as something else holds it.
    void track(const std::shared_ptr<NavMesh3D>& mesh);
    void track(const std::shared_ptr<const NavVolume3D>& volume);
    void track(const std::shared_ptr<Crowd3D>& crowd);

    // Holds a mesh whose tiles wait for their rebuild until every one is in place, so what waits for the mesh hears of it, also once nothing else holds the mesh.
    void keepUntilUpToDate(const std::shared_ptr<NavMesh3D>& mesh);

  private:
    // Whether the tiles of a mesh wait for their rebuild or an agent of a world moves.
    [[nodiscard]] bool isMoving(const core::FrameClock& clock) const;

    // The meshes of the world, or null for a world that has none.
    [[nodiscard]] static std::shared_ptr<WorldMeshes3D> findMeshes(const nodes::World& world);

    // Meshes, volumes and crowds draw in the views of 3D, whose units are meters.
    void draw(debug::DebugDrawClient target) override;

    // Reads the `navigation3d` section of `haylen.json`, whose key `backend` names the backend that new meshes take.
    void readSection(const core::AppConfig& config);

    BackendRegistry3D backends;
    std::unique_ptr<Backends3DService> backendsService;
    core::LiveObjects<NavMesh3D> meshes;
    std::vector<std::shared_ptr<NavMesh3D>> rebuilding;
    core::LiveObjects<const NavVolume3D> volumes;
    core::LiveObjects<Crowd3D> crowds;
    std::shared_ptr<TreeMeshes3D> treeMeshes;
    std::unique_ptr<NavMeshes3DService> meshesService;
    std::unique_ptr<Agents3DService> agentsService;
    std::shared_ptr<const AgentComponent3D> agent;
    std::shared_ptr<const ObstacleComponent3D> obstacle;
    HaylenObject nodesObject{};
    HaylenObject drawingsObject{};
    debug::DrawingsClient drawings;
    HaylenHandle drawer = 0;
};

} // namespace haylen::navigation3d
