#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <span>
#include <vector>

#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::particles3d {

// Vectors on a grid over a box, such as the wind around a building or a swirl that software for effects wrote, which push or carry the particles inside the box. Between the samples the vectors blend, and outside the box there are none.
class VectorField3D final {
  public:
    // The samples along each axis, whose first and last ones stand on the sides of the area.
    struct Options {
        int width = 0;
        int height = 0;
        int depth = 0;
        math::Box3D area{};
    };

    static constexpr int kMinSide = 2;
    static constexpr int kMaxSide = 256;
    static constexpr std::size_t kMaxSamples = std::size_t{1} << 22U;

    // Takes one vector for each sample, along `x` first, then along `y` and then along `z`. Throws `std::invalid_argument` for sides, an area or vectors that a field cannot hold.
    VectorField3D(const Options& value, std::vector<math::Vec3> samples);

    // Takes the vector that the function returns for the place of each sample.
    VectorField3D(const Options& value, const std::function<math::Vec3(math::Vec3)>& sample);

    // The vector at a place in the space of the area, or nothing outside of it.
    [[nodiscard]] std::optional<math::Vec3> getValue(math::Vec3 point) const noexcept;

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }
    [[nodiscard]] std::span<const math::Vec3> getValues() const noexcept {
        return values;
    }

    // The length of the longest vector.
    [[nodiscard]] float getLongest() const noexcept {
        return longest;
    }

  private:
    [[nodiscard]] static Options check(const Options& value);
    [[nodiscard]] static std::vector<math::Vec3> fill(const Options& value, const std::function<math::Vec3(math::Vec3)>& sample);
    [[nodiscard]] static std::size_t getCount(const Options& value) noexcept;

    Options options;
    std::vector<math::Vec3> values;
    float longest = 0.0F;
};

} // namespace haylen::particles3d
