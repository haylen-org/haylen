#include "haylen/3d/animation/Animation3DPlugin.hpp"

#include <memory>

#include "3d/animation/AnimatorComponent3D.hpp"
#include "3d/animation/BoneAttachmentComponent3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/nodes/NodesPlugin.hpp"

namespace haylen::animation3d {

void Animation3DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.animation3d");
    definition.setName("3D animation");
    definition.provide(*this);
    definition.hook<&Animation3DPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&Animation3DPlugin::update>(core::Stages::kUpdate);
}

Animation3DPlugin::Animation3DPlugin() = default;

Animation3DPlugin::~Animation3DPlugin() = default;

void Animation3DPlugin::start(core::Engine& engine) {
    animator = std::make_shared<AnimatorComponent3D>(engine.getTypes());
    boneAttachment = std::make_shared<BoneAttachmentComponent3D>(engine.getTypes(), animator);
    nodes::ComponentTypes& types = engine.getService<nodes::NodesPlugin>().getComponentTypes();
    types.add(animator);
    types.add(boneAttachment);
}

void Animation3DPlugin::stop(core::Engine&) {
    players.clear();
    batches.clear();
}

void Animation3DPlugin::update(core::Engine&, const core::Plugin::StageContext&) {
    animator->deliverEvents();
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
