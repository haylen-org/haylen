#include "haylen/2d/lighting/LightFlicker2D.hpp"

#include <algorithm>

namespace haylen::lighting2d {

thread_local std::array<LightFlicker2D::Entry, LightFlicker2D::kCachedSeeds> LightFlicker2D::entries;
thread_local std::size_t LightFlicker2D::nextEntry = 0;

const math::Noise2D& LightFlicker2D::noiseFor(std::uint64_t seed) noexcept {
    for (const Entry& entry : entries) {
        if (entry.seed == seed) {
            return entry.noise;
        }
    }

    Entry& replaced = entries[nextEntry];
    nextEntry = (nextEntry + 1) % kCachedSeeds;
    replaced.seed = seed;
    replaced.noise = math::Noise2D(seed);
    return replaced.noise;
}

float LightFlicker2D::intensity(double time, float speed, float amount, std::uint64_t seed) noexcept {
    const float wave = 0.5F + 0.5F * noiseFor(seed).slidingFractal(0.0F, static_cast<float>(seed % 97U), time * speed, 0.0, {.octaves = 3});
    return 1.0F - amount * std::clamp(wave, 0.0F, 1.0F);
}

} // namespace haylen::lighting2d
