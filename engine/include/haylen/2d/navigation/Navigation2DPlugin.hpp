#pragma once

#include <array>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/2d/navigation/BackendRegistry2D.hpp"
#include "haylen/2d/navigation/Crowd2D.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/LiveObjects.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/DrawerProvider.hpp"
#include "haylen/debug/DrawingsClient.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/World.hpp"

namespace haylen::core {
class FrameClock;
}

namespace haylen::navigation2d {

class AgentComponent2D;
class Agents2DService;
class Backends2DService;
class NavMeshes2DService;
class ObstacleComponent2D;
class TreeMeshes2D;
class WorldMeshes2D;

// Holds the backends of 2D navigation, to which the built-in plugin `haylen.navigation2d.delaunay` adds `delaunay`, the selected one unless a plugin selects another or the key `backend` of the `navigation2d` section of `haylen.json` chooses one by its name. A plugin adds its own backend through `getBackends` in its `start`, which runs after this one, and selects it there, or through the registry `haylen.navigation2d.Backends2D` of the plugin contract, which lends the backends of the engine to the plugins that wrap them. Registers the `navMesh2d` asset type for `.navmesh2d` files, which the selected backend checks and assembles on a worker thread. It follows the navigation meshes and crowds that the app holds, starts the rebuilds of the tiles of the meshes at the start of every frame on the task pool, so an app that redraws on change draws while a tile waits, keeps the meshes of the worlds of nodes with the crowds of their agents, which it steps in every frame, registers the component types `agent2d` and `obstacle2d` of 2D nodes, and draws the meshes and the agents of the crowds for the `navigation2d` debug drawing in every canvas of the world, which it adds to `haylen.debug.Drawings` while that service runs.
class Navigation2DPlugin final : public core::Plugin, public debug::DrawerProvider {
  public:
    static constexpr std::string_view kService = "haylen.navigation2d.Navigation2D";
    static constexpr std::string_view kDrawing = "navigation2d";
    static constexpr std::string_view kSection = "navigation2d";
    static constexpr std::array<std::string_view, 1> kSectionKeys{"backend"};

    // The key of the part of a world of nodes that holds its meshes.
    static constexpr std::string_view kWorldPart = "haylen.navigation2d";

    Navigation2DPlugin();
    ~Navigation2DPlugin() override;

    Navigation2DPlugin(const Navigation2DPlugin&) = delete;
    Navigation2DPlugin& operator=(const Navigation2DPlugin&) = delete;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& context);
    void stepCrowds(core::Engine& engine, const core::Plugin::StageContext& context);
    void stop(core::Engine& engine) override;

    [[nodiscard]] BackendRegistry2D& getBackends() noexcept {
        return backends;
    }

    // Gives the world of nodes a mesh that its `agent2d` components walk and its `obstacle2d` components carve, in place of the mesh that the name had, and returns the crowd of its agents, which steps while the world runs. The plugin follows the mesh, so the tiles that obstacles, links and new geometry change rebuild while the app runs. A world holds several meshes under names of their own, such as the ground and the water, and an agent without a name walks the one without a name. A null mesh takes the one of the name out of the world and returns null. Throws `std::invalid_argument` for options out of their range.
    std::shared_ptr<Crowd2D> setMesh(nodes::World& world, std::shared_ptr<NavMesh2D> mesh, std::string_view name = {}, const Crowd2D::Options& options = Crowd2D::kDefaultOptions);

    // The mesh of the name in the world and the crowd of its agents, or null.
    [[nodiscard]] std::shared_ptr<NavMesh2D> findMesh(const nodes::World& world, std::string_view name = {}) const;
    [[nodiscard]] std::shared_ptr<Crowd2D> findCrowd(const nodes::World& world, std::string_view name = {}) const;

    // The component types `agent2d`, whose components `Agent2D` handles, and `obstacle2d`.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getAgentType() const noexcept;
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getObstacleType() const noexcept;

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    // Follows a mesh or a crowd for as long as something else holds it.
    void track(const std::shared_ptr<NavMesh2D>& mesh);
    void track(const std::shared_ptr<Crowd2D>& crowd);

    // Holds a mesh whose tiles wait for their rebuild until every one is in place, so what waits for the mesh hears of it, also once nothing else holds the mesh.
    void keepUntilUpToDate(const std::shared_ptr<NavMesh2D>& mesh);

  private:
    // Whether the tiles of a mesh wait for their rebuild or an agent of a world moves.
    [[nodiscard]] bool isMoving(const core::FrameClock& clock) const;

    // The meshes of the world, or null for a world that has none.
    [[nodiscard]] static std::shared_ptr<WorldMeshes2D> findMeshes(const nodes::World& world);

    // Meshes and crowds draw in the canvases of the world and of render targets, in the units of the world.
    void draw(debug::DebugDrawClient target) override;
    void noteUndrawn();

    // Reads the `navigation2d` section of `haylen.json`, whose key `backend` names the backend that new meshes take.
    void readSection(const core::AppConfig& config);

    BackendRegistry2D backends;
    std::unique_ptr<Backends2DService> backendsService;
    core::LiveObjects<NavMesh2D> meshes;
    std::vector<std::shared_ptr<NavMesh2D>> rebuilding;
    core::LiveObjects<Crowd2D> crowds;
    std::shared_ptr<TreeMeshes2D> treeMeshes;
    std::unique_ptr<NavMeshes2DService> meshesService;
    std::unique_ptr<Agents2DService> agentsService;
    std::shared_ptr<const AgentComponent2D> agent;
    std::shared_ptr<const ObstacleComponent2D> obstacle;
    HaylenObject lifetimesObject{};
    HaylenObject nodesObject{};
    HaylenObject drawingsObject{};
    bool undrawnNoted = false;
};

} // namespace haylen::navigation2d
