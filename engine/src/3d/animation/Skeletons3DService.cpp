#include "3d/animation/Skeletons3DService.hpp"

#include <cstddef>
#include <format>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "haylen/3d/animation/Skeleton3DClient.hpp"
#include "haylen/3d/animation/SkeletonValues3D.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::animation3d {

void Skeletons3DService::start(core::Engine& owner) noexcept {
    skeletons.start(owner);
}

void Skeletons3DService::stop() {
    skeletons.stop();
}

HaylenHandle Skeletons3DService::create(HaylenOwner owner, const Skeletons3DClient::Options& options) {
    std::vector<Skeleton3D::Bone> bones;
    bones.reserve(options.bones.size());
    for (const HaylenAnimation3DSkeleton3DBone& given : options.bones) {
        const auto bone = Skeleton3DClient::Bone::fromC(given);
        if (bone.parent < -1) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The bone \"{}\" of the skeleton names the parent {}. Name the index of a bone before it, or -1 for a root.", bone.name, bone.parent));
        }

        Skeleton3D::Bone& made = bones.emplace_back(Skeleton3D::Bone{.name = std::string(bone.name), .rest = SkeletonValues3D::fromContract(bone.rest)});
        if (bone.parent >= 0) {
            made.parent = static_cast<std::size_t>(bone.parent);
        }
    }

    return skeletons.add(core::ContractError::asInvalidResult([&] { return std::make_shared<Skeleton3D>(std::move(bones)); }), owner);
}

HaylenInstance Skeletons3DService::getInstance(HaylenHandle skeleton) {
    return skeletons.getInstance(skeleton);
}

HaylenHandle Skeletons3DService::fromInstance(HaylenInstance instance, HaylenOwner owner) {
    return skeletons.fromInstance(instance, owner);
}

void Skeletons3DService::release(HaylenHandle skeleton) {
    skeletons.release(skeleton);
}

} // namespace haylen::animation3d
