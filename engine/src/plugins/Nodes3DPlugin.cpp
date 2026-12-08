#include "haylen/plugins/Nodes3DPlugin.hpp"

#include <memory>

#include "haylen/core/Engine.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Stages.hpp"

namespace haylen::plugins {

void Nodes3DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.nodes3d");
    definition.setName("3D nodes");
    definition.provide(*this);
    definition.hook<&Nodes3DPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&Nodes3DPlugin::fixedUpdate>(core::Stages::kFixedUpdate);
    definition.hook<&Nodes3DPlugin::update>(core::Stages::kUpdate);
    definition.hook<&Nodes3DPlugin::lateUpdate>(core::Stages::kLateUpdate);
}

void Nodes3DPlugin::start(core::Engine& engine) {
    clock = &engine.getClock();
}

void Nodes3DPlugin::stop(core::Engine&) {
    trees.clear();
    clock = nullptr;
}

void Nodes3DPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool Nodes3DPlugin::isMoving() const {
    return clock != nullptr && trees.any([this](const nodes3d::NodeTree3D& tree) { return clock->canProcess(tree.getProcessMode()) && tree.getComponents().isAnimating(); });
}

void Nodes3DPlugin::fixedUpdate(core::Engine&, const core::Plugin::StageContext& context) {
    const float stepSeconds = context.step;
    run(nodes3d::ComponentType3D::Phase::FixedUpdate, stepSeconds);
}

void Nodes3DPlugin::update(core::Engine&, const core::Plugin::StageContext& context) {
    const float deltaSeconds = context.delta;
    run(nodes3d::ComponentType3D::Phase::Update, deltaSeconds);
}

// The trees update after their late components, which are the last to move nodes in the frame.
void Nodes3DPlugin::lateUpdate(core::Engine& engine, const core::Plugin::StageContext& context) {
    const float deltaSeconds = context.delta;
    run(nodes3d::ComponentType3D::Phase::LateUpdate, deltaSeconds);
    core::JobSystem& jobs = engine.getJobs();
    trees.forEach([&jobs](nodes3d::NodeTree3D& tree) { tree.update(&jobs); });
}

std::shared_ptr<nodes3d::NodeTree3D> Nodes3DPlugin::createTree() {
    std::shared_ptr<nodes3d::NodeTree3D> tree = nodes3d::NodeTree3D::create();
    trees.add(tree);
    return tree;
}

void Nodes3DPlugin::run(nodes3d::ComponentType3D::Phase phase, float seconds) {
    // clang-format off
    trees.forEach([this, phase, seconds](nodes3d::NodeTree3D& tree) {
        if (clock->canProcess(tree.getProcessMode())) {
            tree.getComponents().run(phase, seconds);
        }
    });
    // clang-format on
}

} // namespace haylen::plugins
