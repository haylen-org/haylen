#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::math {

// Deterministic xoshiro256** generator. The same seed always produces the same sequence on every platform.
class Random final {
  public:
    explicit Random(std::uint64_t seed = 0x9E3779B97F4A7C15ULL) noexcept;

    // Returns a generator with a seed of the system, whose numbers differ in every run, for dice that nothing has to repeat.
    [[nodiscard]] static Random fromEntropy();

    void reseed(std::uint64_t seed) noexcept;

    // The whole state of the generator, which a replay or the snapshots of a simulation take back to draw the same numbers again.
    using State = std::array<std::uint64_t, 4>;

    void save(State& value) const noexcept {
        value = state;
    }

    // Throws `std::invalid_argument` for a state of zeros, which would draw only zeros.
    void restore(const State& value);

    // The hash of the state, which is the same on every platform.
    [[nodiscard]] std::uint64_t computeStateHash() const noexcept;

    [[nodiscard]] std::uint64_t nextU64() noexcept;
    [[nodiscard]] std::uint32_t nextU32() noexcept;
    [[nodiscard]] float nextFloat() noexcept;
    [[nodiscard]] float range(float minimum, float maximum) noexcept;
    [[nodiscard]] int range(int minimum, int maximum) noexcept;
    [[nodiscard]] bool chance(float probability) noexcept;
    // Throws `std::invalid_argument` when a weight is negative or not finite, or when no weight is positive.
    [[nodiscard]] std::size_t weightedIndex(std::span<const float> weights);

    // Returns a point spread evenly through the ball of `radius` around the origin.
    [[nodiscard]] Vec3 inSphere(float radius = 1.0F) noexcept;
    // Returns a point spread evenly over the sphere of `radius` around the origin.
    [[nodiscard]] Vec3 onSphere(float radius = 1.0F) noexcept;
    // Returns a unit direction spread evenly over the directions within `angle` radians of `axis`, such as the sparks of a fountain. Throws `std::invalid_argument` for an axis without a direction or an angle outside 0 to pi.
    [[nodiscard]] Vec3 inCone(Vec3 axis, float angle);
    // Returns a point spread evenly through the box.
    [[nodiscard]] Vec3 inBox(const Box3D& box) noexcept;

    template <typename T> void shuffle(std::span<T> values) noexcept {
        for (std::size_t index = values.size(); index > 1; --index) {
            const auto other = static_cast<std::size_t>(nextU64() % index);
            std::swap(values[index - 1], values[other]);
        }
    }

  private:
    [[nodiscard]] static std::uint64_t splitMix(std::uint64_t& seed) noexcept;

    State state{};
};

} // namespace haylen::math
