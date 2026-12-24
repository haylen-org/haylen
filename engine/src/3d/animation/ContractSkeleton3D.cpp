#include "3d/animation/ContractSkeleton3D.hpp"

#include <format>
#include <optional>

#include "haylen/3d/animation/SkeletonValues3D.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::animation3d {

std::size_t ContractSkeleton3D::find(const Skeleton3D& skeleton, std::uint64_t bone) {
    if (bone >= skeleton.getBoneCount()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The skeleton has {} bones, so it has no bone {}.", skeleton.getBoneCount(), bone));
    }

    return static_cast<std::size_t>(bone);
}

std::uint64_t ContractSkeleton3D::getBoneCount() noexcept {
    return skeleton.getBoneCount();
}

Skeleton3DClient::Bone ContractSkeleton3D::getBone(std::uint64_t bone) {
    return SkeletonValues3D::toContract(skeleton.getBones()[find(skeleton, bone)]);
}

std::uint64_t ContractSkeleton3D::findBone(std::string_view name) {
    const std::optional<std::size_t> bone = skeleton.findBone(name);
    if (!bone) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The skeleton has no bone \"{}\".", name));
    }

    return *bone;
}

} // namespace haylen::animation3d
