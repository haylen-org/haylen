#include "animation/ContractStateGraphTarget.hpp"

#include <cstddef>
#include <utility>

#include "haylen/animation/BoneWeight.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Easing.hpp"

namespace haylen::animation {

ContractStateGraphTarget::ContractStateGraphTarget(StateGraphTargetClient target, core::Lifetime owner) : client(target), lifetime(std::move(owner)) {}

const StateGraphTargetClient& ContractStateGraphTarget::getClient() const {
    if (lifetime.isEnded()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, "The plugin that animates the character of this state graph player let go of the character. Let go of the player too.");
    }

    return client;
}

bool ContractStateGraphTarget::hasClip(std::string_view name) const {
    return getClient().hasClip(name);
}

bool ContractStateGraphTarget::canBlend() const {
    return getClient().canBlend();
}

float ContractStateGraphTarget::getDuration(std::string_view clip) const {
    return getClient().getDuration(clip);
}

double ContractStateGraphTarget::getTime() const {
    return getClient().getPlayback().time;
}

double ContractStateGraphTarget::getElapsed() const {
    return getClient().getPlayback().elapsed;
}

float ContractStateGraphTarget::getCycleDuration() const {
    return getClient().getPlayback().cycleDuration;
}

void ContractStateGraphTarget::play(const std::string& clip, double share, const StateGraph::Fade& fade) {
    getClient().play({.clip = clip, .share = share, .fadeSeconds = fade.seconds, .curve = core::EnumNames<math::Easing::Type>::name(fade.curve), .sync = fade.sync});
}

// The weights of every mask lie one after another, and the clips point into them once no more join.
void ContractStateGraphTarget::blend(std::span<const BlendTree::Leaf> leaves, float weight) {
    weights.clear();
    for (const BlendTree::Leaf& leaf : leaves) {
        if (leaf.mask == nullptr) {
            continue;
        }

        for (const auto& [bone, share] : *leaf.mask) {
            weights.push_back(BoneWeight::toC({.bone = bone, .weight = share}));
        }
    }

    given.clear();
    std::size_t first = 0;
    for (const BlendTree::Leaf& leaf : leaves) {
        const std::size_t count = leaf.mask != nullptr ? leaf.mask->size() : 0;
        given.push_back(StateGraphTargetClient::Leaf::toC({
            .key = leaf.key,
            .clip = leaf.clip,
            .weight = leaf.weight,
            .speed = leaf.speed,
            .loop = leaf.loop,
            .additive = leaf.additive,
            .mask = std::span(weights).subspan(first, count),
            .hasSeek = leaf.seek.has_value(),
            .seek = leaf.seek.value_or(0.0F),
            .hasGroup = leaf.group.has_value(),
            .group = leaf.group.value_or(0),
        }));
        first += count;
    }

    getClient().blend({.leaves = given, .weight = weight});
}

} // namespace haylen::animation
