#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::particles3d {

// The live particles of an emitter in parallel arrays, in the order they were born. Every array holds room for the most particles, so no step allocates, and the arrays of the features that a configuration leaves out stay empty.
struct ParticleStore3D {
    struct Features {
        bool tints = false;
        bool aspects = false;
        bool frames = false;
        bool flags = false;
        bool axes = false;
        bool held = false;
        std::size_t trailLength = 0;
    };

    // A particle that hit something stops when it sticks, and reports the hit to the sub-emitters and the observers of its step.
    static constexpr std::uint8_t kStuck = 1;
    static constexpr std::uint8_t kHit = 2;

    // A particle that left the bounds came back on the other side in this step, so nothing lies on the way between where it was and where it is.
    static constexpr std::uint8_t kWrapped = 4;

    // Makes room for the particles and the features, where a feature that turns on gives the live particles its neutral value.
    void configure(const Features& used, std::size_t capacity);
    void clear() noexcept;

    // Moves the particles and the points of their trails.
    void shiftOrigin(const math::DVec3& offset) noexcept;

    // Removes the particles whose life ended, which keeps the order of the others.
    void removeExpired();

    // Records the points that came due in the trail of every particle, the newest one where the particle is.
    void sampleTrails(std::size_t points);

    [[nodiscard]] std::size_t size() const noexcept {
        return positions.size();
    }

    // How much of its life a particle has behind it, from 0 to 1.
    [[nodiscard]] float getLife(std::size_t index) const noexcept {
        const float life = ages[index] / lifetimes[index];
        return life < 1.0F ? life : 1.0F;
    }
    [[nodiscard]] bool isExpired(std::size_t index) const noexcept {
        return ages[index] >= lifetimes[index];
    }

    std::vector<math::Vec3> positions;
    std::vector<math::Vec3> velocities;
    std::vector<float> ages;
    std::vector<float> lifetimes;
    std::vector<float> startSizes;
    std::vector<float> endSizes;
    std::vector<float> rotations;
    std::vector<float> spins;
    std::vector<float> radial;
    std::vector<float> tangential;
    std::vector<math::Color> tints;
    std::vector<float> aspects;
    std::vector<std::uint32_t> frames;
    std::vector<std::uint8_t> flags;
    std::vector<math::Vec3> axes;

    // One bit for each observer whose condition holds for the particle.
    std::vector<std::uint32_t> held;

    // The trail of each particle takes a block of points of the length of the features, the newest first.
    std::vector<std::uint16_t> trailCounts;
    std::vector<math::Vec3> trails;
    Features features;

  private:
    template <typename Visit> void forEachArray(Visit&& visit);
};

} // namespace haylen::particles3d
