#include "haylen/nodes/NodesPlugin.hpp"

#include "haylen/core/Engine.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Stages.hpp"

namespace haylen::nodes {

void NodesPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.nodes");
    definition.setName("Nodes");
    definition.provide(*this);
    definition.hook<&NodesPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&NodesPlugin::fixedUpdate>(core::Stages::kFixedUpdate);
    definition.hook<&NodesPlugin::update>(core::Stages::kUpdate);
    definition.hook<&NodesPlugin::lateUpdate>(core::Stages::kLateUpdate);
}

void NodesPlugin::start(core::Engine& engine) {
    clock = &engine.getClock();
}

void NodesPlugin::stop(core::Engine&) {
    trees.clear();
    clock = nullptr;
}

void NodesPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool NodesPlugin::isMoving() const {
    return clock != nullptr && trees.any([this](const NodeTree& tree) { return clock->canProcess(tree.getProcessMode()) && tree.getComponents().isAnimating(); });
}

void NodesPlugin::fixedUpdate(core::Engine&, const core::Plugin::StageContext& context) {
    const float stepSeconds = context.step;
    run(ComponentType::Phase::FixedUpdate, stepSeconds);
}

void NodesPlugin::update(core::Engine&, const core::Plugin::StageContext& context) {
    const float deltaSeconds = context.delta;
    run(ComponentType::Phase::Update, deltaSeconds);
}

// The trees update after their late components, which are the last to move nodes in the frame.
void NodesPlugin::lateUpdate(core::Engine& engine, const core::Plugin::StageContext& context) {
    const float deltaSeconds = context.delta;
    run(ComponentType::Phase::LateUpdate, deltaSeconds);
    core::JobSystem& jobs = engine.getJobs();
    trees.forEach([&jobs](NodeTree& tree) { tree.update(&jobs); });
}

void NodesPlugin::run(ComponentType::Phase phase, float seconds) {
    // clang-format off
    trees.forEach([this, phase, seconds](NodeTree& tree) {
        if (clock->canProcess(tree.getProcessMode())) {
            tree.getComponents().run(phase, seconds);
        }
    });
    // clang-format on
}

} // namespace haylen::nodes
