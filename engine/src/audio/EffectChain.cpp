#include "audio/EffectChain.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <stdexcept>
#include <utility>

#include "audio/EffectNode.hpp"

namespace haylen::audio {

EffectChain::~EffectChain() {
    for (const std::shared_ptr<Effect>& effect : effects) {
        ma_node_detach_output_bus(nodeOf(*effect), 0);
        effect->attached = false;
    }

    for (const std::shared_ptr<Effect>& effect : leading) {
        ma_node_detach_output_bus(nodeOf(*effect), 0);
    }
}

void EffectChain::add(std::shared_ptr<Effect> effect) {
    if (!effect) {
        throw std::invalid_argument("An audio effect is required.");
    }

    if (effect->attached) {
        throw std::invalid_argument("The audio effect already processes another bus or voice.");
    }

    if (effect->node && effect->node->getGraph() != ma_engine_get_node_graph(&engine)) {
        throw std::invalid_argument("The audio effect belongs to another mixer.");
    }

    prepare(*effect);
    ma_node* previous = effects.empty() ? getHead() : nodeOf(*effects.back());
    ma_node_attach_output_bus(nodeOf(*effect), 0, destination, 0);
    ma_node_attach_output_bus(previous, 0, nodeOf(*effect), 0);
    effect->attached = true;
    effects.push_back(std::move(effect));
}

void EffectChain::remove(const Effect& effect) {
    const auto found = std::ranges::find_if(effects, [&effect](const std::shared_ptr<Effect>& candidate) { return candidate.get() == &effect; });
    if (found == effects.end()) {
        return;
    }

    const auto position = static_cast<std::size_t>(found - effects.begin());
    ma_node* previous = position == 0 ? getHead() : nodeOf(*effects[position - 1]);
    ma_node* next = position + 1 < effects.size() ? nodeOf(*effects[position + 1]) : destination;
    ma_node_attach_output_bus(previous, 0, next, 0);
    ma_node_detach_output_bus(nodeOf(effect), 0);
    (*found)->attached = false;
    effects.erase(found);
}

void EffectChain::setDestination(ma_node* value) {
    ma_node* last = effects.empty() ? getHead() : nodeOf(*effects.back());
    ma_node_attach_output_bus(last, 0, value, 0);
    destination = value;
}

// The last leading effect takes the place of the source for the effects of the chain, which the source now reaches through every leading effect.
void EffectChain::addLeading(std::shared_ptr<Effect> effect) {
    prepare(*effect);
    ma_node* next = effects.empty() ? destination : nodeOf(*effects.front());
    ma_node_attach_output_bus(nodeOf(*effect), 0, next, 0);
    ma_node_attach_output_bus(getHead(), 0, nodeOf(*effect), 0);
    effect->attached = true;
    leading.push_back(std::move(effect));
}

void EffectChain::removeLeading(const Effect& effect) {
    const auto found = std::ranges::find(leading, &effect, &std::shared_ptr<Effect>::get);
    ma_node* const previous = found == leading.begin() ? source : nodeOf(**std::prev(found));
    const auto following = std::next(found);
    ma_node* const first = effects.empty() ? destination : nodeOf(*effects.front());
    ma_node* const next = following == leading.end() ? first : nodeOf(**following);
    ma_node_attach_output_bus(previous, 0, next, 0);
    ma_node_detach_output_bus(nodeOf(effect), 0);
    leading.erase(found);
}

// The nodes go with the graph they joined, so every effect makes its node again in the graph of the next chain it joins.
std::vector<std::shared_ptr<Effect>> EffectChain::release() {
    for (const std::shared_ptr<Effect>& effect : leading) {
        effect->node.reset();
    }

    for (const std::shared_ptr<Effect>& effect : effects) {
        effect->node.reset();
        effect->attached = false;
    }

    leading.clear();
    return std::exchange(effects, {});
}

ma_node* EffectChain::getHead() const noexcept {
    return leading.empty() ? source : nodeOf(*leading.back());
}

// A detached effect is out of reach of the audio thread, so every chain it joins prepares it afresh, without the sound it still held from its last bus or voice. It joins the node graph of the first mixer that uses it.
void EffectChain::prepare(Effect& effect) {
    const std::uint32_t channels = ma_engine_get_channels(&engine);
    effect.prepare(ma_engine_get_sample_rate(&engine), channels);
    if (!effect.node) {
        effect.node = std::make_unique<EffectNode>(*ma_engine_get_node_graph(&engine), effect, channels);
    }
}

float EffectChain::getTail() const noexcept {
    float tail = 0.0F;
    for (const std::shared_ptr<Effect>& effect : leading) {
        tail += effect->getTail();
    }

    for (const std::shared_ptr<Effect>& effect : effects) {
        tail += effect->getTail();
    }

    return tail;
}

ma_node* EffectChain::nodeOf(const Effect& effect) noexcept {
    return effect.node->get();
}

} // namespace haylen::audio
