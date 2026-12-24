#include "3d/animation/ContractSkeleton3D.hpp"

#include <format>
#include <optional>

#include "haylen/core/ContractError.hpp"

namespace haylen::animation3d {

Skeleton3DClient::Transform ContractSkeleton3D::toContract(const math::Transform3D& transform) noexcept {
    return {.position = transform.position, .rotation = transform.rotation, .scale = transform.scale};
}

Skeleton3DClient::Bone ContractSkeleton3D::toContract(const Skeleton3D::Bone& bone) noexcept {
    return {.name = bone.name, .parent = bone.parent ? static_cast<std::int64_t>(*bone.parent) : -1, .rest = toContract(bone.rest)};
}

math::Transform3D ContractSkeleton3D::fromContract(const Skeleton3DClient::Transform& transform) noexcept {
    return {.position = transform.position, .rotation = transform.rotation, .scale = transform.scale};
}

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
    return toContract(skeleton.getBones()[find(skeleton, bone)]);
}

std::uint64_t ContractSkeleton3D::findBone(std::string_view name) {
    const std::optional<std::size_t> bone = skeleton.findBone(name);
    if (!bone) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The skeleton has no bone \"{}\".", name));
    }

    return *bone;
}

} // namespace haylen::animation3d
