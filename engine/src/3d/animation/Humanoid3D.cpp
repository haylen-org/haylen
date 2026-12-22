#include "haylen/3d/animation/Humanoid3D.hpp"

namespace haylen::animation3d {

using enum Humanoid3D::Bone;

const std::array<std::optional<Humanoid3D::Bone>, Humanoid3D::kBoneCount> Humanoid3D::kParents{
    std::nullopt, Hips, Spine, Chest, UpperChest, Neck, Head, Head, Head, Hips, LeftUpperLeg, LeftLowerLeg, LeftFoot, Hips, RightUpperLeg, RightLowerLeg, RightFoot, UpperChest, LeftShoulder, LeftUpperArm, LeftLowerArm, UpperChest, RightShoulder, RightUpperArm, RightLowerArm, LeftHand, LeftThumbMetacarpal, LeftThumbProximal, LeftHand, LeftIndexProximal, LeftIndexIntermediate, LeftHand, LeftMiddleProximal, LeftMiddleIntermediate, LeftHand, LeftRingProximal, LeftRingIntermediate, LeftHand, LeftLittleProximal, LeftLittleIntermediate, RightHand, RightThumbMetacarpal, RightThumbProximal, RightHand, RightIndexProximal, RightIndexIntermediate, RightHand, RightMiddleProximal, RightMiddleIntermediate, RightHand, RightRingProximal, RightRingIntermediate, RightHand, RightLittleProximal, RightLittleIntermediate,
};

std::optional<Humanoid3D::Bone> Humanoid3D::getParent(Bone bone) noexcept {
    return kParents[static_cast<std::size_t>(bone)];
}

bool Humanoid3D::isRequired(Bone bone) noexcept {
    switch (bone) {
    case Hips:
    case Spine:
    case Head:
    case LeftUpperLeg:
    case LeftLowerLeg:
    case LeftFoot:
    case RightUpperLeg:
    case RightLowerLeg:
    case RightFoot:
    case LeftUpperArm:
    case LeftLowerArm:
    case LeftHand:
    case RightUpperArm:
    case RightLowerArm:
    case RightHand:
        return true;
    default:
        return false;
    }
}

bool Humanoid3D::isAbove(Bone ancestor, Bone bone) noexcept {
    std::optional<Bone> parent = getParent(bone);
    while (parent) {
        if (*parent == ancestor) {
            return true;
        }

        parent = getParent(*parent);
    }

    return false;
}

} // namespace haylen::animation3d
