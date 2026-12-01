#include "haylen/math/GerstnerWaves3D.hpp"

#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/math/Math.hpp"

namespace haylen::math {

// Each wave sharpens its crests by its share of the steepness that the waves take together without folding over, and travels at the speed that deep water gives its length.
GerstnerWaves3D::GerstnerWaves3D(std::vector<Wave> list) : waves(std::move(list)) {
    if (waves.size() > kMaxWaves) {
        throw std::invalid_argument(std::format("Gerstner waves take at most {} waves.", kMaxWaves));
    }

    for (const Wave& wave : waves) {
        const bool directed = std::isfinite(wave.direction.x) && std::isfinite(wave.direction.y) && wave.direction.getLength() > 0.0F;
        const bool sized = std::isfinite(wave.wavelength) && wave.wavelength > 0.0F && std::isfinite(wave.amplitude) && wave.amplitude >= 0.0F;
        const bool shaped = std::isfinite(wave.steepness) && wave.steepness >= 0.0F && wave.steepness <= 1.0F && std::isfinite(wave.phase);
        if (!directed || !sized || !shaped) {
            throw std::invalid_argument("A Gerstner wave needs a direction that is not zero, a wavelength above zero, an amplitude of zero or more, a steepness from 0 to 1 and a finite phase.");
        }
    }

    const auto count = static_cast<float>(waves.size());
    constants.reserve(waves.size());
    for (const Wave& wave : waves) {
        const float number = Math::kTau / wave.wavelength;
        const float sharpness = wave.amplitude > 0.0F ? wave.steepness / (number * wave.amplitude * count) : 0.0F;
        constants.push_back({.direction = wave.direction.getNormalized(), .number = number, .frequency = std::sqrt(Math::kStandardGravity * number), .sharpness = sharpness});
        maxHeight += wave.amplitude;
    }
}

float GerstnerWaves3D::angleOf(std::size_t index, Vec2 point, float time) const noexcept {
    const Constants& wave = constants[index];
    return wave.number * Vec2::dot(wave.direction, point) - wave.frequency * time + waves[index].phase;
}

Vec3 GerstnerWaves3D::getDisplacement(Vec2 point, float time) const noexcept {
    Vec3 moved{};
    for (std::size_t index = 0; index < waves.size(); ++index) {
        const Constants& wave = constants[index];
        const float amplitude = waves[index].amplitude;
        const float angle = angleOf(index, point, time);
        const float along = wave.sharpness * amplitude * std::cos(angle);
        moved += {wave.direction.x * along, amplitude * std::sin(angle), wave.direction.y * along};
    }

    return moved;
}

// The water over the point rested where its displacement along the plane started, which a few passes find for waves that do not fold over.
GerstnerWaves3D::Sample GerstnerWaves3D::sample(Vec2 point, float time) const noexcept {
    Vec2 rest = point;
    for (int pass = 0; pass < kInversePasses; ++pass) {
        const Vec3 moved = getDisplacement(rest, time);
        rest = point - Vec2{moved.x, moved.z};
    }

    Sample result;
    Vec3 slope{};
    float lift = 0.0F;
    for (std::size_t index = 0; index < waves.size(); ++index) {
        const Constants& wave = constants[index];
        const float amplitude = waves[index].amplitude;
        const float angle = angleOf(index, rest, time);
        const float sine = std::sin(angle);
        const float cosine = std::cos(angle);
        result.height += amplitude * sine;
        slope += {wave.direction.x * wave.number * amplitude * cosine, 0.0F, wave.direction.y * wave.number * amplitude * cosine};
        lift += wave.sharpness * wave.number * amplitude * sine;
        const float along = wave.sharpness * amplitude * wave.frequency * sine;
        result.velocity += {wave.direction.x * along, -amplitude * wave.frequency * cosine, wave.direction.y * along};
    }

    result.normal = Vec3{-slope.x, 1.0F - lift, -slope.z}.getNormalized();
    return result;
}

} // namespace haylen::math
