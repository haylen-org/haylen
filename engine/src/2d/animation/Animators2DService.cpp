#include "2d/animation/Animators2DService.hpp"

#include <format>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>

#include "2d/animation/ContractSkeleton2D.hpp"
#include "animation/ContractStateGraphs.hpp"
#include "haylen/2d/animation/Animation2DPlugin.hpp"
#include "haylen/2d/animation/Pose2D.hpp"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodePlacement2D.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/Node.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::animation2d {

void Animators2DService::getBones(std::uint64_t tree, std::uint64_t node, HaylenSink bones) {
    const std::shared_ptr<const Skeleton2D> skeleton = find(tree, node).getSkeleton();
    if (!skeleton) {
        return;
    }

    for (const Skeleton2D::Bone& bone : skeleton->getBones()) {
        const HaylenAnimation2DSkeleton2DBone written = Skeleton2DClient::Bone::toC(ContractSkeleton2D::toContract(bone));
        bones.write(bones.user, &written);
    }
}

void Animators2DService::readPose(std::uint64_t tree, std::uint64_t node, Animators2DClient::PoseSpace space, varn_dataview* values) {
    const Animator2D animator = find(tree, node);
    const std::shared_ptr<const Pose2D> pose = animator.getPose();
    if (!pose) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The animator of \"{}\" has no skeleton, so it has no pose to read. Give it a skeleton first.", animator.getComponent().getNode().getPath()));
    }

    const bool local = core::ContractEnums::check(space, "space of a pose") == Animators2DClient::PoseSpace::Local;
    const std::span<const Pose2D::BonePose> bones = pose->getBonePoses();
    // clang-format off
    core::ContractError::asInvalidResult([&] {
        core::FloatBuffer buffer(varn::dataview::DataView::share(values));
        const std::span<float> floats = buffer.getValues();
        if (floats.size() != bones.size() * kBoneFloats) {
            throw std::invalid_argument(std::format("A pose of {} bones needs a view of {} floats, five for each bone, while it was given {}.", bones.size(), bones.size() * kBoneFloats, floats.size()));
        }

        for (std::size_t bone = 0; bone < bones.size(); ++bone) {
            const Pose2D::BonePose& own = bones[bone];
            const nodes2d::NodePlacement2D place = local ? nodes2d::NodePlacement2D{.position = own.position, .rotation = own.rotation, .scale = own.scale} : nodes2d::NodePlacement2D::of(pose->getBoneWorld(bone));
            const std::span<float, kBoneFloats> written = floats.subspan(bone * kBoneFloats).first<kBoneFloats>();
            written[0] = place.position.x;
            written[1] = place.position.y;
            written[2] = place.rotation;
            written[3] = place.scale.x;
            written[4] = place.scale.y;
        }
    });
    // clang-format on
}

HaylenHandle Animators2DService::makeStateGraphPlayer(std::uint64_t tree, std::uint64_t node, HaylenHandle graph, std::string_view layer, HaylenOwner owner) {
    return animation::ContractStateGraphs::createPlayer(getEngine(), graph, std::make_shared<Animator2D::StateGraphTarget>(find(tree, node), std::string(layer)), owner);
}

std::shared_ptr<const nodes::ComponentType> Animators2DService::getAnimatorType() const {
    return plugin.getAnimatorType();
}

SkeletonModifier2D::Target Animators2DService::findTarget(std::uint64_t tree, const Animators2DClient::ModifierOptions& options) const {
    SkeletonModifier2D::Target target{.node = {}, .transform = ContractSkeleton2D::fromContract(options.target)};
    if (options.targetNode != 0) {
        target.node = nodes2d::Node2D::from(findNode(tree, options.targetNode));
    }

    return target;
}

SkeletonModifiers2D& Animators2DService::getKinds() const {
    return plugin.getSkeletonModifiers();
}

} // namespace haylen::animation2d
