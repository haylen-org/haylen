#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "haylen/math/WeightedChoice.hpp"

namespace haylen::math {
class Random;
}

namespace haylen::procedural {

// Picks what stands at each point of a scatter by weight, optionally with the weights of the layer that holds a value of the point, such as a biome or a height, for the scatters of both dimensions.
class ScatterTypes final {
  public:
    // A layer gives its weights to the points whose value lies between its minimum and maximum.
    struct Layer {
        float minimum = -1.0F;
        float maximum = 1.0F;
        std::vector<float> weights{};
    };

    // The layers take the place of the weights. Without either, every point has the type 0. Throws `std::invalid_argument` for weights that `math::WeightedChoice` rejects.
    ScatterTypes(std::span<const float> weights, std::span<const Layer> layerList);

    // The type of a point with the value, by the first layer that holds it, or nothing outside every layer.
    [[nodiscard]] std::optional<std::uint32_t> pick(float value, math::Random& random) const;

  private:
    struct Range {
        float minimum = 0.0F;
        float maximum = 0.0F;
        math::WeightedChoice choice;
    };

    std::optional<math::WeightedChoice> plain{};
    std::vector<Range> layers{};
};

} // namespace haylen::procedural
