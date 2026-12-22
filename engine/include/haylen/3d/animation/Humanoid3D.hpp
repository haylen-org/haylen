#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "haylen/core/EnumTable.hpp"

namespace haylen::animation3d {

// The humanoid profile: the standard bones of a human body, which a `BoneMap3D` gives the bones of a skeleton, so a clip of one humanoid plays on another. Every bone has the bone of the profile above it, and the fifteen bones of the hips, the spine, the head, the arms, the hands, the legs and the feet are required, while the chest, the neck, the shoulders, the eyes, the jaw, the toes and the fingers are optional.
class Humanoid3D final {
  public:
    enum class Bone : std::uint8_t {
        Hips,
        Spine,
        Chest,
        UpperChest,
        Neck,
        Head,
        LeftEye,
        RightEye,
        Jaw,
        LeftUpperLeg,
        LeftLowerLeg,
        LeftFoot,
        LeftToes,
        RightUpperLeg,
        RightLowerLeg,
        RightFoot,
        RightToes,
        LeftShoulder,
        LeftUpperArm,
        LeftLowerArm,
        LeftHand,
        RightShoulder,
        RightUpperArm,
        RightLowerArm,
        RightHand,
        LeftThumbMetacarpal,
        LeftThumbProximal,
        LeftThumbDistal,
        LeftIndexProximal,
        LeftIndexIntermediate,
        LeftIndexDistal,
        LeftMiddleProximal,
        LeftMiddleIntermediate,
        LeftMiddleDistal,
        LeftRingProximal,
        LeftRingIntermediate,
        LeftRingDistal,
        LeftLittleProximal,
        LeftLittleIntermediate,
        LeftLittleDistal,
        RightThumbMetacarpal,
        RightThumbProximal,
        RightThumbDistal,
        RightIndexProximal,
        RightIndexIntermediate,
        RightIndexDistal,
        RightMiddleProximal,
        RightMiddleIntermediate,
        RightMiddleDistal,
        RightRingProximal,
        RightRingIntermediate,
        RightRingDistal,
        RightLittleProximal,
        RightLittleIntermediate,
        RightLittleDistal,
    };

    static constexpr std::size_t kBoneCount = 55;

    // The bone of the profile above a bone, nothing for the hips.
    [[nodiscard]] static std::optional<Bone> getParent(Bone bone) noexcept;

    [[nodiscard]] static bool isRequired(Bone bone) noexcept;

    // Whether `ancestor` stands above `bone` in the profile, at any depth.
    [[nodiscard]] static bool isAbove(Bone ancestor, Bone bone) noexcept;

  private:
    static const std::array<std::optional<Bone>, kBoneCount> kParents;
};

} // namespace haylen::animation3d

namespace haylen::core {

template <> struct EnumNames<haylen::animation3d::Humanoid3D::Bone> : EnumTable<haylen::animation3d::Humanoid3D::Bone> {
    static constexpr std::array<Entry, 55> kNames{{{"hips", Value::Hips}, {"spine", Value::Spine}, {"chest", Value::Chest}, {"upperChest", Value::UpperChest}, {"neck", Value::Neck}, {"head", Value::Head}, {"leftEye", Value::LeftEye}, {"rightEye", Value::RightEye}, {"jaw", Value::Jaw}, {"leftUpperLeg", Value::LeftUpperLeg}, {"leftLowerLeg", Value::LeftLowerLeg}, {"leftFoot", Value::LeftFoot}, {"leftToes", Value::LeftToes}, {"rightUpperLeg", Value::RightUpperLeg}, {"rightLowerLeg", Value::RightLowerLeg}, {"rightFoot", Value::RightFoot}, {"rightToes", Value::RightToes}, {"leftShoulder", Value::LeftShoulder}, {"leftUpperArm", Value::LeftUpperArm}, {"leftLowerArm", Value::LeftLowerArm}, {"leftHand", Value::LeftHand}, {"rightShoulder", Value::RightShoulder}, {"rightUpperArm", Value::RightUpperArm}, {"rightLowerArm", Value::RightLowerArm}, {"rightHand", Value::RightHand}, {"leftThumbMetacarpal", Value::LeftThumbMetacarpal}, {"leftThumbProximal", Value::LeftThumbProximal}, {"leftThumbDistal", Value::LeftThumbDistal}, {"leftIndexProximal", Value::LeftIndexProximal}, {"leftIndexIntermediate", Value::LeftIndexIntermediate}, {"leftIndexDistal", Value::LeftIndexDistal}, {"leftMiddleProximal", Value::LeftMiddleProximal}, {"leftMiddleIntermediate", Value::LeftMiddleIntermediate}, {"leftMiddleDistal", Value::LeftMiddleDistal}, {"leftRingProximal", Value::LeftRingProximal}, {"leftRingIntermediate", Value::LeftRingIntermediate}, {"leftRingDistal", Value::LeftRingDistal}, {"leftLittleProximal", Value::LeftLittleProximal}, {"leftLittleIntermediate", Value::LeftLittleIntermediate}, {"leftLittleDistal", Value::LeftLittleDistal}, {"rightThumbMetacarpal", Value::RightThumbMetacarpal}, {"rightThumbProximal", Value::RightThumbProximal}, {"rightThumbDistal", Value::RightThumbDistal}, {"rightIndexProximal", Value::RightIndexProximal}, {"rightIndexIntermediate", Value::RightIndexIntermediate}, {"rightIndexDistal", Value::RightIndexDistal}, {"rightMiddleProximal", Value::RightMiddleProximal}, {"rightMiddleIntermediate", Value::RightMiddleIntermediate}, {"rightMiddleDistal", Value::RightMiddleDistal}, {"rightRingProximal", Value::RightRingProximal}, {"rightRingIntermediate", Value::RightRingIntermediate}, {"rightRingDistal", Value::RightRingDistal}, {"rightLittleProximal", Value::RightLittleProximal}, {"rightLittleIntermediate", Value::RightLittleIntermediate}, {"rightLittleDistal", Value::RightLittleDistal}}};
};

} // namespace haylen::core
