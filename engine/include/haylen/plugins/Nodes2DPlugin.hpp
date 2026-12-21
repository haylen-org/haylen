#pragma once

#include <memory>

#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/core/LiveObjects.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::plugins {

// Registers the `prefab2d` asset type for `.prefab` files, which are checked on a worker thread. It follows the trees that the app creates, so an app that redraws on change draws while the particles of a node live.
class Nodes2DPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.nodes2d.Nodes2D";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    void track(const std::shared_ptr<nodes2d::NodeTree2D>& tree);

  private:
    // Whether the particles of a node of a tree live, which the next update of the tree moves.
    [[nodiscard]] bool isMoving() const;

    core::LiveObjects<nodes2d::NodeTree2D> trees;
};

} // namespace haylen::plugins
