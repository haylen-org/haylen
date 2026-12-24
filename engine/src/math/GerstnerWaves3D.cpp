#include "haylen/math/GerstnerWaves3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <span>
#include <stdexcept>
#include <utility>

#include "haylen/math/Math.hpp"
#include "math/WavePhase.hpp"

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
        maxDrift += sharpness * wave.amplitude;
    }
}

GerstnerWaves3D::Phases GerstnerWaves3D::getPhases(double time) const noexcept {
    Phases phases{};
    for (std::size_t index = 0; index < waves.size(); ++index) {
        phases[index] = WavePhase::at(waves[index].phase, constants[index].frequency, time);
    }

    return phases;
}

float GerstnerWaves3D::getAngle(std::size_t index, Vec2 point, const Phases& phases) const noexcept {
    const Constants& wave = constants[index];
    return wave.number * Vec2::dot(wave.direction, point) + phases[index];
}

Vec3 GerstnerWaves3D::getDisplacement(Vec2 point, double time) const noexcept {
    return displace(point, getPhases(time));
}

Vec3 GerstnerWaves3D::displace(Vec2 point, const Phases& phases) const noexcept {
    Vec3 moved{};
    for (std::size_t index = 0; index < waves.size(); ++index) {
        const Constants& wave = constants[index];
        const float amplitude = waves[index].amplitude;
        const float angle = getAngle(index, point, phases);
        const float along = wave.sharpness * amplitude * Math::cos(angle);
        moved += {wave.direction.x * along, amplitude * Math::sin(angle), wave.direction.y * along};
    }

    return moved;
}

// Each pass takes the step of Newton toward the point, damped by how far the water still is from it, since near a sharp crest a wide stretch of water moves over almost one place and a whole step would overshoot.
Vec2 GerstnerWaves3D::findRest(Vec2 point, const Phases& phases) const noexcept {
    Vec2 rest = point;
    for (int pass = 0; pass < kRestPasses; ++pass) {
        Vec2 away = rest - point;
        float alongX = 1.0F;
        float across = 0.0F;
        float alongY = 1.0F;
        for (std::size_t index = 0; index < waves.size(); ++index) {
            const Constants& wave = constants[index];
            const float angle = getAngle(index, rest, phases);
            const float drift = wave.sharpness * waves[index].amplitude;
            const float squeeze = drift * wave.number * Math::sin(angle);
            away += wave.direction * (drift * Math::cos(angle));
            alongX -= wave.direction.x * wave.direction.x * squeeze;
            across -= wave.direction.x * wave.direction.y * squeeze;
            alongY -= wave.direction.y * wave.direction.y * squeeze;
        }

        const float distance = std::sqrt(Vec2::dot(away, away));
        if (distance <= kRestTolerance) {
            break;
        }

        const float damping = 0.5F * distance / maxDrift;
        alongX += damping;
        alongY += damping;
        const float determinant = alongX * alongY - across * across;
        rest -= Vec2{alongY * away.x - across * away.y, alongX * away.y - across * away.x} / determinant;
    }

    return rest;
}

GerstnerWaves3D::Sample GerstnerWaves3D::sample(Vec2 point, double time) const noexcept {
    const Phases phases = getPhases(time);
    const Vec2 rest = findRest(point, phases);
    Sample result;
    Vec3 slope{};
    float lift = 0.0F;
    for (std::size_t index = 0; index < waves.size(); ++index) {
        const Constants& wave = constants[index];
        const float amplitude = waves[index].amplitude;
        const float angle = getAngle(index, rest, phases);
        const float sine = Math::sin(angle);
        const float cosine = Math::cos(angle);
        result.height += amplitude * sine;
        slope += {wave.direction.x * wave.number * amplitude * cosine, 0.0F, wave.direction.y * wave.number * amplitude * cosine};
        lift += wave.sharpness * wave.number * amplitude * sine;
        const float along = wave.sharpness * amplitude * wave.frequency * sine;
        result.velocity += {wave.direction.x * along, -amplitude * wave.frequency * cosine, wave.direction.y * along};
    }

    result.normal = faceAway({-slope.x, 1.0F - lift, -slope.z});
    return result;
}

// The normal of each point comes from the points beside it, those past the edges taking the point itself, so a grid of two points a side still has a normal.
void GerstnerWaves3D::sampleGrid(const Grid& grid, double time, std::span<float> positions, std::span<float> normals) const {
    const std::size_t count = grid.columns * grid.rows;
    if (grid.columns < 2 || grid.rows < 2 || positions.size() < count * 3 || normals.size() < count * 3) {
        throw std::invalid_argument("A grid of the surface of the sea takes two columns and two rows or more, with room for three floats of the place and three of the normal of each point.");
    }

    const Phases phases = getPhases(time);
    for (std::size_t row = 0; row < grid.rows; ++row) {
        for (std::size_t column = 0; column < grid.columns; ++column) {
            const Vec2 rest{grid.origin.x + grid.step.x * static_cast<float>(column), grid.origin.y + grid.step.y * static_cast<float>(row)};
            const Vec3 moved = displace(rest, phases);
            const std::size_t at = (row * grid.columns + column) * 3;
            positions[at] = rest.x + moved.x;
            positions[at + 1] = moved.y;
            positions[at + 2] = rest.y + moved.z;
        }
    }

    for (std::size_t row = 0; row < grid.rows; ++row) {
        for (std::size_t column = 0; column < grid.columns; ++column) {
            const Vec3 right = readPoint(positions, grid, std::min(column + 1, grid.columns - 1), row);
            const Vec3 left = readPoint(positions, grid, column == 0 ? 0 : column - 1, row);
            const Vec3 ahead = readPoint(positions, grid, column, std::min(row + 1, grid.rows - 1));
            const Vec3 behind = readPoint(positions, grid, column, row == 0 ? 0 : row - 1);
            const Vec3 normal = faceAway(Vec3::cross(ahead - behind, right - left));
            const std::size_t at = (row * grid.columns + column) * 3;
            normals[at] = normal.x;
            normals[at + 1] = normal.y;
            normals[at + 2] = normal.z;
        }
    }
}

// The crest of a wave of full steepness is a point without a normal, which faces up like the still water.
Vec3 GerstnerWaves3D::faceAway(Vec3 normal) noexcept {
    return normal.isZero() || !normal.isFinite() ? Vec3::up() : normal.getNormalized();
}

Vec3 GerstnerWaves3D::readPoint(std::span<const float> positions, const Grid& grid, std::size_t column, std::size_t row) noexcept {
    const std::size_t at = (row * grid.columns + column) * 3;
    return {positions[at], positions[at + 1], positions[at + 2]};
}

} // namespace haylen::math
