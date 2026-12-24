#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/procedural/Region2D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/procedural/ScatterTypes.hpp"

namespace haylen::math {
class Random;
}

namespace haylen::procedural2d {

// Places things such as trees, rocks and enemies over a region, keeps them out of exclusion zones and gives each one a type by weight, optionally with the weights of the biome layer found at its position. The same generator state always gives the same points.
class Scatter2D final {
  public:
    // The method `Random` places the area times the density in points, `Grid` places one point per cell of `spacing` size moved randomly by up to `jitter` times half the spacing, and `Poisson` keeps points at least `spacing` apart.
    enum class Method : std::uint8_t {
        Random,
        Grid,
        Poisson,
    };

    // A layer gives its type weights to the points whose biome value lies between its minimum and maximum. Points outside every layer are dropped.
    using Layer = procedural::ScatterTypes::Layer;

    // The density map returns 0 to 1 at a point. The methods `Random` and `Grid` keep each point with that probability, and `Poisson` spaces points from `spacing` where the map is 1 to `maximumSpacing` where it is 0, so `Poisson` with a density map needs a `maximumSpacing` of at least the spacing. Layers need a biome function, such as fractal noise.
    struct Options {
        Method method = Method::Random;
        float density = 0.001F;
        float spacing = 32.0F;
        float maximumSpacing = 0.0F;
        float jitter = 1.0F;
        int attempts = 30;
        std::function<float(math::Vec2)> densityMap{};
        std::vector<Region2D> exclusions{};
        std::vector<float> weights{};
        std::function<float(math::Vec2)> biome{};
        std::vector<Layer> layers{};
    };

    struct Point {
        math::Vec2 position{};
        std::uint32_t type = 0;
    };

    // Throws `std::invalid_argument` for a density that is negative or not finite, a spacing that is not positive and finite, a region whose edges are not finite, a Poisson density map without a `maximumSpacing` of at least the spacing, a region that would need more than 16777216 points or Poisson grid cells, layers without a biome function, a biome function without layers, or weights that `math::WeightedChoice` rejects.
    [[nodiscard]] static std::vector<Point> generate(const Region2D& region, const Options& options, math::Random& random);

  private:
    static constexpr double kMaxPoints = 16777216.0;

    [[nodiscard]] static std::vector<math::Vec2> place(const Region2D& region, const Options& options, math::Random& random);
    [[nodiscard]] static std::vector<math::Vec2> placeRandom(const Region2D& region, const Options& options, math::Random& random);
    [[nodiscard]] static std::vector<math::Vec2> placeGrid(const Region2D& region, const Options& options, math::Random& random);
    [[nodiscard]] static std::vector<math::Vec2> placePoisson(const Region2D& region, const Options& options, math::Random& random);
    [[nodiscard]] static bool isExcluded(const Options& options, math::Vec2 point) noexcept;
    [[nodiscard]] static bool keepsByDensity(const Options& options, math::Vec2 point, math::Random& random);
    static void requirePointCount(double count);
};

} // namespace haylen::procedural2d

namespace haylen::core {

template <> struct EnumNames<haylen::procedural2d::Scatter2D::Method> : EnumTable<haylen::procedural2d::Scatter2D::Method> {
    static constexpr std::array<Entry, 3> kNames{{{"random", Value::Random}, {"grid", Value::Grid}, {"poisson", Value::Poisson}}};
};

} // namespace haylen::core
