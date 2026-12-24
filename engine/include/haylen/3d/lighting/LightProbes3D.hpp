#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <span>
#include <vector>

#include "haylen/3d/lighting/LightHarmonics3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::lighting3d {

// The baked light of the probes of a grid: the light that reaches each one from every side, for a grid of the same counts at any place and size. The light lies along the axes of the grid, so it turns with it. The probes are a value whose copies share their light, so every grid that holds them holds the same light.
class LightProbes3D final {
  public:
    // The probes along each axis of a grid, and in a whole grid.
    static constexpr int kMinCount = 2;
    static constexpr int kMaxCount = 64;
    static constexpr int kMaxProbes = 16384;

    struct Options {
        // The probes along the x, y and z axis of the grid.
        std::array<int, 3> counts{2, 2, 2};

        // The light of each probe, along x first, then along z and then along y, so the probes of one height lie side by side.
        std::vector<LightHarmonics3D> harmonics{};

        // How much the light of each probe counts, from 0 to 1, or nothing for probes that all count. A probe inside a wall takes 0, so the light around it comes from the probes beside it.
        std::vector<float> weights{};
    };

    static void describe(core::TypeBuilder<LightProbes3D>& type);

    // Throws `std::invalid_argument` with a sentence for counts that `checkCounts` refuses, for harmonics or weights that do not match the count of the probes, for light that is not finite and for weights outside 0 to 1.
    explicit LightProbes3D(Options options);

    // Throws `std::invalid_argument` for fewer than 2 or more than 64 probes along an axis and for more than 16384 in the grid.
    static void checkCounts(const std::array<int, 3>& counts);

    // The counts of a vector, as the component and the scripts give them. Throws `std::invalid_argument` for numbers that are not whole, and as `checkCounts` does.
    [[nodiscard]] static std::array<int, 3> readCounts(math::Vec3 value);
    [[nodiscard]] static math::Vec3 toVector(const std::array<int, 3>& counts) noexcept {
        return {static_cast<float>(counts[0]), static_cast<float>(counts[1]), static_cast<float>(counts[2])};
    }

    [[nodiscard]] const std::array<int, 3>& getCounts() const noexcept {
        return state->counts;
    }
    [[nodiscard]] std::span<const LightHarmonics3D> getHarmonics() const noexcept {
        return state->harmonics;
    }
    [[nodiscard]] std::span<const float> getWeights() const noexcept {
        return state->weights;
    }

    // The place of a probe in the lists of a grid of the counts.
    [[nodiscard]] static std::size_t getIndex(const std::array<int, 3>& counts, int x, int y, int z) noexcept {
        return static_cast<std::size_t>((y * counts[2] + z) * counts[0] + x);
    }

    // The light at a place of the grid, from 0 to 1 along each of its axes, blended between the eight probes around it as the renderer blends them. A place outside takes the light of the nearest side, and a place whose probes all weigh 0 takes none. Throws `std::invalid_argument` for a place that is not finite.
    [[nodiscard]] LightHarmonics3D sample(math::Vec3 place) const;

    // Whether a probe around a place of the grid counts there, which no probe around a place inside a wall does.
    [[nodiscard]] bool isLit(math::Vec3 place) const;

    [[nodiscard]] bool operator==(const LightProbes3D& other) const noexcept {
        return state == other.state;
    }

  private:
    // The least weight of the probes around a place that gives light, as the renderer reads them.
    static constexpr float kLeastWeight = 0.001F;

    // Adds the light of the eight probes around a place, each by its weight, and returns the sum of the weights.
    float gather(math::Vec3 place, LightHarmonics3D& light) const;

    std::shared_ptr<const Options> state;
};

} // namespace haylen::lighting3d
