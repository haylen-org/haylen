#pragma once

#include <memory>
#include <string_view>

#include "haylen/2d/navigation/Crowd2D.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/LiveObjects.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/DrawerProvider.hpp"
#include "haylen/debug/DrawingsClient.hpp"

namespace haylen::navigation2d {

// Registers the `navMesh2d` asset type for `.navmesh2d` files, which are checked and triangulated on a worker thread. It follows the navigation meshes and crowds that the app holds, starts the rebuilds of the tiles of the meshes at the start of every frame on the task pool, so an app that redraws on change draws while a tile waits, and draws the meshes and the agents of the crowds for the `navigation2d` debug drawing in every canvas of the world, which it adds to `haylen.debug.Drawings` while that service runs.
class Navigation2DPlugin final : public core::Plugin, public debug::DrawerProvider {
  public:
    static constexpr std::string_view kService = "haylen.navigation2d.Navigation2D";
    static constexpr std::string_view kDrawing = "navigation2d";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& context);
    void stop(core::Engine& engine) override;

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    // Follows a mesh or a crowd for as long as something else holds it.
    void track(const std::shared_ptr<NavMesh2D>& mesh);
    void track(const std::shared_ptr<Crowd2D>& crowd);

  private:
    // Whether the tiles of a mesh wait for their rebuild.
    [[nodiscard]] bool isMoving() const;

    // Meshes and crowds draw in the canvases of the world and of render targets, in the units of the world.
    void draw(debug::DebugDrawClient target) override;

    core::LiveObjects<NavMesh2D> meshes;
    core::LiveObjects<Crowd2D> crowds;
    HaylenObject drawingsObject{};
    debug::DrawingsClient drawings;
    HaylenHandle drawer = 0;
};

} // namespace haylen::navigation2d
