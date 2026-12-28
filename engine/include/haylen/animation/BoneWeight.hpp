// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `fefb89fe4e67aa7f9d73a39aeb2781a4ecff6ac8e4cc5c550e4ee598947129d2`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation.h"
#include "haylen/core/ContractValues.hpp"

namespace haylen::animation {

// The share of a bone in a mask.
struct BoneWeight {
    static constexpr std::uint64_t kType = HAYLEN_ANIMATION_BONE_WEIGHT_TYPE;
    static constexpr std::string_view kTypeName = "haylen.animation.BoneWeight";

    std::string_view bone{};
    float weight{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenAnimationBoneWeight toC(const BoneWeight& value) noexcept {
        HaylenAnimationBoneWeight result{};
        result.header.type = kType;
        result.header.next = value.next;
        result.bone = haylen::core::ContractValues::toC(value.bone);
        result.weight = value.weight;
        return result;
    }
    [[nodiscard]] static BoneWeight fromC(const HaylenAnimationBoneWeight& value) noexcept {
        BoneWeight result;
        result.bone = haylen::core::ContractValues::fromC(value.bone);
        result.weight = value.weight;
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::animation
