#pragma once

#include <memory>

#include "haylen/3d/navigation/NavMesh.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/plugins/LiveObjects.hpp"

namespace haylen::plugins {

// Registers the `navmesh` asset type for `.navmesh` files, which are checked and assembled on a worker thread. It follows the navigation meshes that the app holds and starts the rebuilds of their tiles at the start of every frame on the task pool, so an app that redraws on change draws while a tile waits.
class Navigation3DPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.navigation3d.Navigation3DPlugin";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& context);
    void stop(core::Engine& engine) override;

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    void track(const std::shared_ptr<navigation3d::NavMesh>& mesh);

  private:
    // Whether the tiles of a mesh wait for their rebuild.
    [[nodiscard]] bool isMoving() const;

    LiveObjects<navigation3d::NavMesh> meshes;
};

} // namespace haylen::plugins
