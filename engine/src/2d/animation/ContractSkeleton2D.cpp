#include "2d/animation/ContractSkeleton2D.hpp"

#include <format>
#include <optional>

#include "haylen/core/ContractError.hpp"

namespace haylen::animation2d {

Skeleton2DClient::Transform ContractSkeleton2D::toContract(const nodes2d::NodePlacement2D& transform) noexcept {
    return {.position = transform.position, .rotation = transform.rotation, .scale = transform.scale};
}

nodes2d::NodePlacement2D ContractSkeleton2D::fromContract(const Skeleton2DClient::Transform& transform) noexcept {
    return {.position = transform.position, .rotation = transform.rotation, .scale = transform.scale};
}

Skeleton2DClient::Bone ContractSkeleton2D::toContract(const Skeleton2D::Bone& bone) noexcept {
    return {.name = bone.name, .hasParent = bone.parent.has_value(), .parent = bone.parent.value_or(0), .rest = {.position = bone.position, .rotation = bone.rotation, .scale = bone.scale}, .length = bone.length};
}

std::size_t ContractSkeleton2D::find(const Skeleton2D& skeleton, std::uint64_t bone) {
    if (bone >= skeleton.getBones().size()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The skeleton has {} bones, so it has no bone {}.", skeleton.getBones().size(), bone));
    }

    return static_cast<std::size_t>(bone);
}

std::uint64_t ContractSkeleton2D::getBoneCount() noexcept {
    return skeleton.getBones().size();
}

Skeleton2DClient::Bone ContractSkeleton2D::getBone(std::uint64_t bone) {
    return toContract(skeleton.getBones()[find(skeleton, bone)]);
}

std::uint64_t ContractSkeleton2D::findBone(std::string_view name) {
    const std::optional<std::size_t> bone = skeleton.findBone(name);
    if (!bone) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The skeleton has no bone \"{}\".", name));
    }

    return *bone;
}

} // namespace haylen::animation2d
