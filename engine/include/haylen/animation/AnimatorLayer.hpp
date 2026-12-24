// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `c62d3af3489bde0b7b4e069905ae6569d6f5d70f40758e4670851f63d2461976`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/animation/BoneWeight.hpp"
#include "haylen/animation/LayerMode.hpp"
#include "haylen/animation/Loop.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation.h"
#include "haylen/core/ContractValues.hpp"

namespace haylen::animation {

// A layer over the clip of an animator, in 2D and in 3D alike.
struct AnimatorLayer {
    std::string_view clip{};
    LayerMode mode{};
    float weight{};
    std::span<const HaylenAnimationBoneWeight> mask{};
    Loop loop{};
    float speed{};
    bool sync{};
    bool holding{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenAnimationAnimatorLayer toC(const AnimatorLayer& value) noexcept {
        HaylenAnimationAnimatorLayer result{};
        result.header.type = HAYLEN_ANIMATION_ANIMATOR_LAYER_TYPE;
        result.header.next = value.next;
        result.clip = haylen::core::ContractValues::toC(value.clip);
        result.mode = static_cast<std::uint32_t>(value.mode);
        result.weight = value.weight;
        result.mask = value.mask.data();
        result.maskCount = value.mask.size();
        result.loop = static_cast<std::uint32_t>(value.loop);
        result.speed = value.speed;
        result.sync = value.sync;
        result.holding = value.holding;
        return result;
    }
    [[nodiscard]] static AnimatorLayer fromC(const HaylenAnimationAnimatorLayer& value) noexcept {
        AnimatorLayer result;
        result.clip = haylen::core::ContractValues::fromC(value.clip);
        result.mode = static_cast<LayerMode>(value.mode);
        result.weight = value.weight;
        result.mask = value.maskCount == 0 ? std::span<const HaylenAnimationBoneWeight>() : std::span<const HaylenAnimationBoneWeight>(value.mask, value.maskCount);
        result.loop = static_cast<Loop>(value.loop);
        result.speed = value.speed;
        result.sync = value.sync;
        result.holding = value.holding;
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::animation
