#pragma once

#include <memory>
#include <string_view>

#include "haylen/core/FrameClock.hpp"
#include "haylen/core/LiveObjects.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::nodes {

// Holds the registry of the component types of the nodes of both dimensions, where built-in types and the types of plugins register, registers the `prefab` asset type for `.prefab` files, which are checked on a worker thread, and the `listener2d` component type of 2D nodes, which places the listener of the audio service while one runs, and runs the trees that it follows: their components in the fixed steps, before the scenes update and after them, by the process mode of each tree, and then the update of each tree on the job system, so the world state of every node is current before anything draws.
class NodesPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.nodes.Nodes";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void fixedUpdate(core::Engine& engine, const core::Plugin::StageContext& context);
    void update(core::Engine& engine, const core::Plugin::StageContext& context);
    void lateUpdate(core::Engine& engine, const core::Plugin::StageContext& context);

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    [[nodiscard]] ComponentTypes& getComponentTypes() noexcept {
        return types;
    }

    // Makes a tree of a dimension, such as `nodes3d::NodeTree3D`, that the plugin follows while something else holds it.
    template <typename Tree> [[nodiscard]] std::shared_ptr<Tree> createTree() {
        std::shared_ptr<Tree> tree = Tree::create();
        trees.add(tree);
        return tree;
    }

  private:
    // Whether a component of a tree that runs moves by itself, so an app that redraws on change draws while an animator plays.
    [[nodiscard]] bool isMoving() const;

    void run(ComponentType::Phase phase, float seconds);

    // The clock of the engine, whose pause decides which trees run.
    const core::FrameClock* clock = nullptr;
    ComponentTypes types;
    HaylenObject audioObject{};
    core::LiveObjects<NodeTree> trees;
};

} // namespace haylen::nodes
