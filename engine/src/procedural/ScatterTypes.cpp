#include "haylen/procedural/ScatterTypes.hpp"

#include <algorithm>

#include "haylen/math/Random.hpp"

namespace haylen::procedural {

ScatterTypes::ScatterTypes(std::span<const float> weights, std::span<const Layer> layerList) {
    if (!weights.empty()) {
        plain.emplace(weights);
    }

    for (const Layer& layer : layerList) {
        layers.push_back({.minimum = layer.minimum, .maximum = layer.maximum, .choice = math::WeightedChoice(layer.weights)});
    }
}

std::optional<std::uint32_t> ScatterTypes::pick(float value, math::Random& random) const {
    if (layers.empty()) {
        return plain ? static_cast<std::uint32_t>(plain->pick(random)) : 0U;
    }

    const auto layer = std::ranges::find_if(layers, [value](const Range& range) { return value >= range.minimum && value <= range.maximum; });
    if (layer == layers.end()) {
        return std::nullopt;
    }

    return static_cast<std::uint32_t>(layer->choice.pick(random));
}

} // namespace haylen::procedural
