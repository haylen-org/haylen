#pragma once

#include <memory>
#include <string_view>

#include "haylen/3d/nodes/ComponentRegistry3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/plugins/LiveObjects.hpp"

namespace haylen::plugins {

// Holds the registry of the component types of 3D nodes, where built-in types and the types of plugins register, and runs the trees that it follows: their components in the fixed steps, before the scenes update and after them, by the process mode of each tree, and then the update of each tree on the job system, so the world state of every node is current before anything draws.
class Nodes3DPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.nodes3d.Nodes3DPlugin";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void fixedUpdate(core::Engine& engine, const core::Plugin::StageContext& context);
    void update(core::Engine& engine, const core::Plugin::StageContext& context);
    void lateUpdate(core::Engine& engine, const core::Plugin::StageContext& context);

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    [[nodiscard]] nodes3d::ComponentRegistry3D& getComponentTypes() noexcept {
        return types;
    }

    // Makes a tree that the plugin follows while something else holds it.
    [[nodiscard]] std::shared_ptr<nodes3d::NodeTree3D> createTree();

  private:
    // Whether a component of a tree that runs moves by itself, so an app that redraws on change draws while an animator plays.
    [[nodiscard]] bool isMoving() const;

    void run(nodes3d::ComponentType3D::Phase phase, float seconds);

    // The clock of the engine, whose pause decides which trees run.
    const core::FrameClock* clock = nullptr;
    nodes3d::ComponentRegistry3D types;
    LiveObjects<nodes3d::NodeTree3D> trees;
};

} // namespace haylen::plugins
