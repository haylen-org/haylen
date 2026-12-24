#include "haylen/3d/animation/Animation3DPlugin.hpp"

#include <memory>
#include <utility>

#include "3d/animation/AnimatorComponent3D.hpp"
#include "3d/animation/Animators3DService.hpp"
#include "3d/animation/BoneAttachmentComponent3D.hpp"
#include "3d/animation/Clips3DService.hpp"
#include "3d/animation/ScriptNodes3D.hpp"
#include "3d/animation/SkeletonModifiers3DService.hpp"
#include "3d/animation/Skeletons3DService.hpp"
#include "3d/animation/TimelinePlayers3DService.hpp"
#include "3d/animation/Timelines3DService.hpp"
#include "haylen/3d/animation/Animators3DClient.hpp"
#include "haylen/3d/animation/CcdIk3D.hpp"
#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/Clips3DClient.hpp"
#include "haylen/3d/animation/ConvertTransform3D.hpp"
#include "haylen/3d/animation/CopyTransform3D.hpp"
#include "haylen/3d/animation/FabrikIk3D.hpp"
#include "haylen/3d/animation/FootPlacement3D.hpp"
#include "haylen/3d/animation/Ground3D.hpp"
#include "haylen/3d/animation/JacobianIk3D.hpp"
#include "haylen/3d/animation/LimitAngularVelocity3D.hpp"
#include "haylen/3d/animation/LimitRotation3D.hpp"
#include "haylen/3d/animation/LookAt3D.hpp"
#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/animation/SkeletonModifiers3DClient.hpp"
#include "haylen/3d/animation/Skeletons3DClient.hpp"
#include "haylen/3d/animation/SplineIk3D.hpp"
#include "haylen/3d/animation/SpringBones3D.hpp"
#include "haylen/3d/animation/Timeline3D.hpp"
#include "haylen/3d/animation/TimelinePlayers3DClient.hpp"
#include "haylen/3d/animation/Timelines3DClient.hpp"
#include "haylen/3d/animation/TrackedBody3D.hpp"
#include "haylen/3d/animation/TrackedFace3D.hpp"
#include "haylen/3d/animation/TrackedHand3D.hpp"
#include "haylen/3d/animation/TwistDistribution3D.hpp"
#include "haylen/3d/animation/TwoBoneIk3D.hpp"
#include "haylen/animation/AnimationPlugin.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/xr/Session.hpp"
#include "haylen/xr/Xr.hpp"

namespace haylen::animation3d {

void Animation3DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.animation3d");
    definition.setName("3D animation");
    definition.provide(*this);
    definition.provide(SkeletonModifiers3DClient::kName, skeletonModifiersService->getObject());
    definition.provide(Animators3DClient::kName, animators->getObject());
    definition.provide(Skeletons3DClient::kName, skeletons->getObject());
    definition.provide(Clips3DClient::kName, clips->getObject());
    definition.provide(Timelines3DClient::kName, sequences->getObject());
    definition.provide(TimelinePlayers3DClient::kName, sequencePlayers->getObject());
    definition.require(animation::AnimationPlugin::kService, animationObject);
    definition.require(nodes::NodesPlugin::kService, nodesObject);
    definition.hook<&Animation3DPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&Animation3DPlugin::weighScriptNodes>(core::Stages::kPreUpdate);
    definition.hook<&Animation3DPlugin::update>(core::Stages::kUpdate);
}

Animation3DPlugin::Animation3DPlugin() : scriptNodes(std::make_unique<ScriptNodes3D>()), skeletonModifiersService(std::make_unique<SkeletonModifiers3DService>(skeletonModifiers)), animators(std::make_unique<Animators3DService>(*this)), skeletons(std::make_unique<Skeletons3DService>()), clips(std::make_unique<Clips3DService>()), sequences(std::make_unique<Timelines3DService>()), sequencePlayers(std::make_unique<TimelinePlayers3DService>(*this)) {}

Animation3DPlugin::~Animation3DPlugin() = default;

void Animation3DPlugin::start(core::Engine& engine) {
    animator = std::make_shared<AnimatorComponent3D>(engine.getTypes(), engine.getService<animation::AnimationPlugin>(), &engine.getJobs());
    boneAttachment = std::make_shared<BoneAttachmentComponent3D>(engine.getTypes(), animator);
    nodes::ComponentTypes& types = engine.getService<nodes::NodesPlugin>().getComponentTypes();
    types.add(animator);
    types.add(boneAttachment);
    addBuiltInModifiers();
    skeletonModifiersService->start(engine.getKernel().getLifetimes());
    engine.getTypes().add<Skeleton3D>();
    engine.getTypes().add<Clip3D>();
    engine.getTypes().add<Timeline3D>();
    engine.getTypes().add<TimelinePlayer3D>();
    animators->start(engine);
    skeletons->start(engine);
    clips->start(engine);
    sequences->start(engine);
    sequencePlayers->start(engine);
    addTimelineType(engine);
}

// A changed file replaces the sequence in place, and the players of the sequence follow it, as `Timeline3D::replace` says.
void Animation3DPlugin::addTimelineType(core::Engine& engine) {
    // clang-format off
    engine.getAssets().addType<std::shared_ptr<animation3d::Timeline3D>, core::Json, animation3d::Timeline3D>({
        .name = "timeline3d",
        .extensions = {".timeline"},
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [](assets::Manager::Request& request) { return animation::AnimationPlugin::readDocument(request.bytes, request.path); },
        .finalize = [](core::Json document, const assets::Manager::Request& request) {
            return std::make_shared<Timeline3D>(Timeline3D::read(core::JsonReader(document, request.path)));
        },
        .view = [](std::shared_ptr<Timeline3D> timeline) { return timeline; },
        .reload = [](const std::shared_ptr<Timeline3D>& timeline, assets::Manager::Request& request) {
            const core::Json document = animation::AnimationPlugin::readDocument(request.bytes, request.path);
            timeline->replace(Timeline3D::read(core::JsonReader(document, request.path)));
        },
    }, getLifetime());
    engine.getAssets().addKind<std::shared_ptr<Timeline3D>, Timeline3D>("timeline3d", engine.getTypes(), [](Timeline3D& timeline, const assets::Manager::Request&) { return timeline.shared_from_this(); });
    // clang-format on
}

void Animation3DPlugin::addBuiltInModifiers() {
    const core::Lifetime owner = getLifetime();
    static_cast<void>(skeletonModifiers.add("twoBone", &TwoBoneIk3D::read, owner));
    static_cast<void>(skeletonModifiers.add("ccd", &CcdIk3D::read, owner));
    static_cast<void>(skeletonModifiers.add("fabrik", &FabrikIk3D::read, owner));
    static_cast<void>(skeletonModifiers.add("jacobian", &JacobianIk3D::read, owner));
    static_cast<void>(skeletonModifiers.add("spline", &SplineIk3D::read, owner));
    static_cast<void>(skeletonModifiers.add("springBones", &SpringBones3D::read, owner));
    static_cast<void>(skeletonModifiers.add("footPlacement", &FootPlacement3D::read, owner));
    static_cast<void>(skeletonModifiers.add("trackedHand", &TrackedHand3D::read, owner));
    static_cast<void>(skeletonModifiers.add("trackedBody", &TrackedBody3D::read, owner));
    static_cast<void>(skeletonModifiers.add("trackedFace", &TrackedFace3D::read, owner));
    static_cast<void>(skeletonModifiers.add("lookAt", &LookAt3D::read, owner));
    static_cast<void>(skeletonModifiers.add("copyTransform", &CopyTransform3D::read, owner));
    static_cast<void>(skeletonModifiers.add("convertTransform", &ConvertTransform3D::read, owner));
    static_cast<void>(skeletonModifiers.add("limitRotation", &LimitRotation3D::read, owner));
    static_cast<void>(skeletonModifiers.add("limitAngularVelocity", &LimitAngularVelocity3D::read, owner));
    static_cast<void>(skeletonModifiers.add("twistDistribution", &TwistDistribution3D::read, owner));
}

void Animation3DPlugin::stop(core::Engine&) {
    scriptNodes->clear();
    players.clear();
    batches.clear();
    timelines.clear();
    sequencePlayers->stop();
    sequences->stop();
    clips->stop();
    skeletons->stop();
    skeletonModifiersService->stop();
    skeletonModifiers = {};
}

// The hands, the body and the face come from the first session of XR that runs, which is the session the person sees.
void Animation3DPlugin::update(core::Engine& engine, const core::Plugin::StageContext&) {
    ModifierPose3D::Surroundings around{.ground = engine.findService<Ground3D>()};
    if (const xr::Xr* xr = engine.findService<xr::Xr>()) {
        for (const std::shared_ptr<xr::Session>& session : xr->getSessions()) {
            if (session->isRunning()) {
                around.hands = session->getHands();
                around.body = &session->getBody();
                around.face = &session->getFace();
                break;
            }
        }
    }

    animator->applyModifiers(around);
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
    return players.any([](const ClipPlayer3D& player) { return player.isMoving(); }) || batches.any([](const PoseBatch3D& batch) { return batch.isMoving(); }) || timelines.any([](const TimelinePlayer3D& player) { return player.isMoving(); });
}

void Animation3DPlugin::track(const std::shared_ptr<ClipPlayer3D>& player) {
    players.add(player);
}

void Animation3DPlugin::track(const std::shared_ptr<PoseBatch3D>& batch) {
    batches.add(batch);
}

void Animation3DPlugin::track(const std::shared_ptr<TimelinePlayer3D>& player) {
    timelines.add(player);
}

std::shared_ptr<const nodes::ComponentType> Animation3DPlugin::getAnimatorType() const noexcept {
    return animator;
}

std::shared_ptr<const nodes::ComponentType> Animation3DPlugin::getBoneAttachmentType() const noexcept {
    return boneAttachment;
}

} // namespace haylen::animation3d
