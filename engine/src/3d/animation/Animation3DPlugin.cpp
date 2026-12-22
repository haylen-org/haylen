#include "haylen/3d/animation/Animation3DPlugin.hpp"

#include <memory>
#include <utility>

#include "3d/animation/AnimatorComponent3D.hpp"
#include "3d/animation/BoneAttachmentComponent3D.hpp"
#include "3d/animation/ScriptNodes3D.hpp"
#include "haylen/animation/AnimationPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/nodes/NodesPlugin.hpp"

namespace haylen::animation3d {

void Animation3DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.animation3d");
    definition.setName("3D animation");
    definition.provide(*this);
    definition.require(animation::AnimationPlugin::kService, animationObject);
    definition.hook<&Animation3DPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&Animation3DPlugin::weighScriptNodes>(core::Stages::kPreUpdate);
    definition.hook<&Animation3DPlugin::update>(core::Stages::kUpdate);
}

Animation3DPlugin::Animation3DPlugin() : scriptNodes(std::make_unique<ScriptNodes3D>()) {}

Animation3DPlugin::~Animation3DPlugin() = default;

void Animation3DPlugin::start(core::Engine& engine) {
    animator = std::make_shared<AnimatorComponent3D>(engine.getTypes(), engine.getService<animation::AnimationPlugin>(), &engine.getJobs());
    boneAttachment = std::make_shared<BoneAttachmentComponent3D>(engine.getTypes(), animator);
    nodes::ComponentTypes& types = engine.getService<nodes::NodesPlugin>().getComponentTypes();
    types.add(animator);
    types.add(boneAttachment);
}

void Animation3DPlugin::stop(core::Engine&) {
    scriptNodes->clear();
    players.clear();
    batches.clear();
}

void Animation3DPlugin::update(core::Engine&, const core::Plugin::StageContext&) {
    animator->deliverEvents();
}

void Animation3DPlugin::weighScriptNodes(core::Engine&, const core::Plugin::StageContext& context) {
    scriptNodes->weigh(context.delta);
}

core::Connection Animation3DPlugin::addScriptNode(const Animator3D& target, std::string name, ScriptNode3D node, core::Lifetime owner) {
    return scriptNodes->add(target, std::move(name), std::move(node), std::move(owner));
}

void Animation3DPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool Animation3DPlugin::isMoving() const {
    return players.any([](const ClipPlayer3D& player) { return player.isMoving(); }) || batches.any([](const PoseBatch3D& batch) { return batch.isMoving(); });
}

void Animation3DPlugin::track(const std::shared_ptr<ClipPlayer3D>& player) {
    players.add(player);
}

void Animation3DPlugin::track(const std::shared_ptr<PoseBatch3D>& batch) {
    batches.add(batch);
}

std::shared_ptr<const nodes::ComponentType> Animation3DPlugin::getAnimatorType() const noexcept {
    return animator;
}

std::shared_ptr<const nodes::ComponentType> Animation3DPlugin::getBoneAttachmentType() const noexcept {
    return boneAttachment;
}

} // namespace haylen::animation3d
