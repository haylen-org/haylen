// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `e1b637cbb04efa0ac7d960e3f8512aebbf47d51e74daf5945a71b6b87153d277`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/animation/AnimatorEvent.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation.h"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::animation {

// What a listener of an animator hears.
struct AnimatorMoment {
    std::uint64_t tree{};
    std::uint64_t node{};
    AnimatorEvent event{};
    std::string_view name{};
    float time{};
    haylen::core::Variant data{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenAnimationAnimatorMoment toC(const AnimatorMoment& value) {
        HaylenAnimationAnimatorMoment result{};
        result.header.type = HAYLEN_ANIMATION_ANIMATOR_MOMENT_TYPE;
        result.header.next = value.next;
        result.tree = value.tree;
        result.node = value.node;
        result.event = static_cast<std::uint32_t>(value.event);
        result.name = haylen::core::ContractValues::toC(value.name);
        result.time = value.time;
        result.data = haylen::core::ContractValues::toC(value.data);
        return result;
    }
    [[nodiscard]] static AnimatorMoment fromC(const HaylenAnimationAnimatorMoment& value) {
        AnimatorMoment result;
        result.tree = value.tree;
        result.node = value.node;
        result.event = static_cast<AnimatorEvent>(value.event);
        result.name = haylen::core::ContractValues::fromC(value.name);
        result.time = value.time;
        result.data = haylen::core::ContractValues::fromC(value.data);
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::animation
