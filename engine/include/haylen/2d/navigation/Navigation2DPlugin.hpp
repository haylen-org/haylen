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

namespace haylen::navigation2d {

class Backends2DService;
class NavMeshes2DService;

// Holds the backends of 2D navigation, to which the built-in plugin `haylen.navigation2d.delaunay` adds `delaunay`, the selected one unless a plugin selects another or the key `backend` of the `navigation2d` section of `haylen.json` chooses one by its name. A plugin adds its own backend through `getBackends` in its `start`, which runs after this one, and selects it there, or through the registry `haylen.navigation2d.Backends2D` of the plugin contract, which lends the backends of the engine to the plugins that wrap them. Registers the `navMesh2d` asset type for `.navmesh2d` files, which the selected backend checks and assembles on a worker thread. It follows the navigation meshes and crowds that the app holds, starts the rebuilds of the tiles of the meshes at the start of every frame on the task pool, so an app that redraws on change draws while a tile waits, and draws the meshes and the agents of the crowds for the `navigation2d` debug drawing in every canvas of the world, which it adds to `haylen.debug.Drawings` while that service runs.
class Navigation2DPlugin final : public core::Plugin, public debug::DrawerProvider {
  public:
    static constexpr std::string_view kService = "haylen.navigation2d.Navigation2D";
    static constexpr std::string_view kDrawing = "navigation2d";
    static constexpr std::string_view kSection = "navigation2d";
    static constexpr std::array<std::string_view, 1> kSectionKeys{"backend"};

    Navigation2DPlugin();
    ~Navigation2DPlugin() override;

    Navigation2DPlugin(const Navigation2DPlugin&) = delete;
    Navigation2DPlugin& operator=(const Navigation2DPlugin&) = delete;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& context);
    void stop(core::Engine& engine) override;

    [[nodiscard]] BackendRegistry2D& getBackends() noexcept {
        return backends;
    }

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    // Follows a mesh or a crowd for as long as something else holds it.
    void track(const std::shared_ptr<NavMesh2D>& mesh);
    void track(const std::shared_ptr<Crowd2D>& crowd);

    // Holds a mesh whose tiles wait for their rebuild until every one is in place, so what waits for the mesh hears of it, also once nothing else holds the mesh.
    void keepUntilUpToDate(const std::shared_ptr<NavMesh2D>& mesh);

  private:
    // Whether the tiles of a mesh wait for their rebuild.
    [[nodiscard]] bool isMoving() const;

    // Meshes and crowds draw in the canvases of the world and of render targets, in the units of the world.
    void draw(debug::DebugDrawClient target) override;

    // Reads the `navigation2d` section of `haylen.json`, whose key `backend` names the backend that new meshes take.
    void readSection(const core::AppConfig& config);

    BackendRegistry2D backends;
    std::unique_ptr<Backends2DService> backendsService;
    std::unique_ptr<NavMeshes2DService> meshesService;
    core::LiveObjects<NavMesh2D> meshes;
    std::vector<std::shared_ptr<NavMesh2D>> rebuilding;
    core::LiveObjects<Crowd2D> crowds;
    HaylenObject lifetimesObject{};
    HaylenObject drawingsObject{};
    debug::DrawingsClient drawings;
    HaylenHandle drawer = 0;
};

} // namespace haylen::navigation2d
