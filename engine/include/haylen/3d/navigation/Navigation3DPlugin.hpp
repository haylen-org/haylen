#pragma once

#include <array>
#include <memory>
#include <string_view>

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

namespace haylen::navigation3d {

class Backends3DService;

// Holds the backends of 3D navigation, to which the built-in plugin `haylen.navigation3d.recast` adds `recast`, the selected one unless a plugin selects another or the key `backend` of the `navigation3d` section of `haylen.json` chooses one by its name. A plugin adds its own backend through `getBackends` in its `start`, which runs after this one, and selects it there, or through the registry `haylen.navigation3d.Backends3D` of the plugin contract, which lends the backends of the engine to the plugins that wrap them. Registers the `navMesh3d` asset type for `.navmesh` files, which the selected backend checks and assembles on a worker thread. It follows the navigation meshes and crowds that the app holds, starts the rebuilds of the tiles of the meshes at the start of every frame on the task pool, so an app that redraws on change draws while a tile waits, and draws the meshes, the volumes and the agents of the crowds for the `navigation3d` debug drawing in every view of 3D, which it adds to `haylen.debug.Drawings` while that service runs.
class Navigation3DPlugin final : public core::Plugin, public debug::DrawerProvider {
  public:
    static constexpr std::string_view kService = "haylen.navigation3d.Navigation3D";
    static constexpr std::string_view kDrawing = "navigation3d";
    static constexpr std::string_view kSection = "navigation3d";
    static constexpr std::array<std::string_view, 1> kSectionKeys{"backend"};

    Navigation3DPlugin();
    ~Navigation3DPlugin() override;

    Navigation3DPlugin(const Navigation3DPlugin&) = delete;
    Navigation3DPlugin& operator=(const Navigation3DPlugin&) = delete;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& context);
    void stop(core::Engine& engine) override;

    [[nodiscard]] BackendRegistry3D& getBackends() noexcept {
        return backends;
    }

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    // Follows a mesh, a volume or a crowd for as long as something else holds it.
    void track(const std::shared_ptr<NavMesh3D>& mesh);
    void track(const std::shared_ptr<const NavVolume3D>& volume);
    void track(const std::shared_ptr<Crowd3D>& crowd);

  private:
    // Whether the tiles of a mesh wait for their rebuild.
    [[nodiscard]] bool isMoving() const;

    // Meshes, volumes and crowds draw in the views of 3D, whose units are meters.
    void draw(debug::DebugDrawClient target) override;

    // Reads the `navigation3d` section of `haylen.json`, whose key `backend` names the backend that new meshes take.
    void readSection(const core::AppConfig& config);

    BackendRegistry3D backends;
    std::unique_ptr<Backends3DService> backendsService;
    core::LiveObjects<NavMesh3D> meshes;
    core::LiveObjects<const NavVolume3D> volumes;
    core::LiveObjects<Crowd3D> crowds;
    HaylenObject drawingsObject{};
    debug::DrawingsClient drawings;
    HaylenHandle drawer = 0;
};

} // namespace haylen::navigation3d
