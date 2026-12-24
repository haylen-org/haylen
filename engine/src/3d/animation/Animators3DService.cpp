#include "3d/animation/Animators3DService.hpp"

#include <format>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "animation/ContractStateGraphs.hpp"
#include "haylen/3d/animation/Animation3DPlugin.hpp"
#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/Clips3DClient.hpp"
#include "haylen/3d/animation/SkeletonValues3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/math/Easing.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/Node.hpp"
#include "haylen/nodes/NodeKeys.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::animation3d {

void Animators3DService::addClip(std::uint64_t tree, std::uint64_t node, HaylenHandle clip) {
    Animator3D animator = find(tree, node);
    std::shared_ptr<const Clip3D> given = static_cast<const Clip3D*>(getEngine().getClient<Clips3DClient>().getInstance(clip).pointer)->shared_from_this();
    core::ContractError::asInvalidResult([&] { animator.addClip(std::move(given)); });
}

void Animators3DService::removeClip(std::uint64_t tree, std::uint64_t node, std::string_view name) {
    find(tree, node).removeClip(name);
}

void Animators3DService::crossfade(std::uint64_t tree, std::uint64_t node, std::string_view clip, const Animators3DClient::Crossfade& options) {
    Animator3D::Crossfade fade{.seconds = options.seconds, .sync = options.sync};
    if (!options.curve.empty()) {
        const std::optional<math::Easing::Type> curve = core::EnumNames<math::Easing::Type>::fromName(options.curve);
        if (!curve) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The engine has no easing curve named \"{}\" for a crossfade. Name a standard one, such as \"sineInOut\".", options.curve));
        }

        fade.curve = *curve;
    }

    if (options.setsTime) {
        fade.time = options.time;
    }

    Animator3D animator = find(tree, node);
    core::ContractError::asInvalidResult([&] { animator.crossfade(clip, fade); });
}

void Animators3DService::fadeSpeed(std::uint64_t tree, std::uint64_t node, float speed, float seconds) {
    Animator3D animator = find(tree, node);
    core::ContractError::asInvalidResult([&] { animator.fadeSpeed(speed, seconds); });
}

void Animators3DService::setRootMotion(std::uint64_t tree, std::uint64_t node, const Animators3DClient::RootMotion& motion) {
    std::optional<Animator3D::RootMotion> root;
    if (!motion.bone.empty()) {
        root.emplace(Animator3D::RootMotion{.bone = std::string(motion.bone), .vertical = motion.vertical, .rotation = motion.rotation, .moveNode = motion.moveNode});
    }

    Animator3D animator = find(tree, node);
    core::ContractError::asInvalidResult([&] { animator.setRootMotion(std::move(root)); });
}

Animators3DClient::RootDelta Animators3DService::getRootDelta(std::uint64_t tree, std::uint64_t node) {
    const Animator3D::RootDelta delta = find(tree, node).getRootDelta();
    return {.position = delta.position, .turn = delta.turn, .seconds = delta.seconds};
}

void Animators3DService::getBones(std::uint64_t tree, std::uint64_t node, HaylenSink bones) {
    const std::shared_ptr<const Skeleton3D> skeleton = find(tree, node).getSkeleton();
    if (!skeleton) {
        return;
    }

    for (const Skeleton3D::Bone& bone : skeleton->getBones()) {
        const HaylenAnimation3DSkeleton3DBone written = Skeleton3DClient::Bone::toC(SkeletonValues3D::toContract(bone));
        bones.write(bones.user, &written);
    }
}

void Animators3DService::readPose(std::uint64_t tree, std::uint64_t node, Animators3DClient::PoseSpace space, varn_dataview* values) {
    const Animator3D animator = find(tree, node);
    const Pose3D* pose = animator.getPose();
    if (pose == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The animator of \"{}\" has no skeleton, so it has no pose to read. Give it a skeleton first.", animator.getComponent().getNode().getPath()));
    }

    const bool model = core::ContractEnums::check(space, "space of a pose") == Animators3DClient::PoseSpace::Model;
    const std::span<const Skeleton3D::Bone> bones = pose->getSkeleton().getBones();
    // clang-format off
    core::ContractError::asInvalidResult([&] {
        core::FloatBuffer buffer(varn::dataview::DataView::share(values));
        const std::span<float> floats = buffer.getValues();
        if (floats.size() != bones.size() * Pose3D::kTransformFloats) {
            throw std::invalid_argument(std::format("A pose of {} bones needs a view of {} floats, ten for each bone, while it was given {}.", bones.size(), bones.size() * Pose3D::kTransformFloats, floats.size()));
        }

        pose->readTransforms(floats);
        for (std::size_t bone = 0; model && bone < bones.size(); ++bone) {
            // The parents come before their bones, so the floats of a parent hold its place in the space of the skeleton already.
            if (bones[bone].parent) {
                const BoneFloats own = at(floats, bone);
                write(own, read(at(floats, *bones[bone].parent)) * read(own));
            }
        }
    });
    // clang-format on
}

HaylenHandle Animators3DService::makeStateGraphPlayer(std::uint64_t tree, std::uint64_t node, HaylenHandle graph, HaylenOwner owner) {
    return animation::ContractStateGraphs::makePlayer(getEngine(), graph, std::make_shared<Animator3D::StateGraphTarget>(find(tree, node)), owner);
}

std::shared_ptr<const nodes::ComponentType> Animators3DService::getAnimatorType() const {
    return plugin.getAnimatorType();
}

SkeletonModifier3D::Target Animators3DService::findTarget(std::uint64_t tree, const Animators3DClient::ModifierOptions& options) const {
    SkeletonModifier3D::Target target{.node = {}, .transform = SkeletonValues3D::fromContract(options.target)};
    if (options.targetNode != 0) {
        target.node = nodes3d::Node3D::from(findNode(tree, options.targetNode));
    }

    return target;
}

SkeletonModifiers3D& Animators3DService::getKinds() const {
    return plugin.getSkeletonModifiers();
}

Animators3DService::BoneFloats Animators3DService::at(std::span<float> floats, std::size_t bone) {
    return floats.subspan(bone * Pose3D::kTransformFloats).first<Pose3D::kTransformFloats>();
}

math::Transform3D Animators3DService::read(BoneFloats floats) noexcept {
    return {.position = {floats[0], floats[1], floats[2]}, .rotation = {floats[3], floats[4], floats[5], floats[6]}, .scale = {floats[7], floats[8], floats[9]}};
}

void Animators3DService::write(BoneFloats floats, const math::Transform3D& transform) noexcept {
    floats[0] = transform.position.x;
    floats[1] = transform.position.y;
    floats[2] = transform.position.z;
    floats[3] = transform.rotation.x;
    floats[4] = transform.rotation.y;
    floats[5] = transform.rotation.z;
    floats[6] = transform.rotation.w;
    floats[7] = transform.scale.x;
    floats[8] = transform.scale.y;
    floats[9] = transform.scale.z;
}

} // namespace haylen::animation3d
