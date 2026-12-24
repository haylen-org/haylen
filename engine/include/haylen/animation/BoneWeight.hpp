// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `e97cd601a138c7e7cb223e772803fd495968f6e7086d0051a10212b0c0d001f3`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation.h"
#include "haylen/core/ContractValues.hpp"

namespace haylen::animation {

// The share of a bone in a mask.
struct BoneWeight {
    std::string_view bone{};
    float weight{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenAnimationBoneWeight toC(const BoneWeight& value) noexcept {
        HaylenAnimationBoneWeight result{};
        result.header.type = HAYLEN_ANIMATION_BONE_WEIGHT_TYPE;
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
