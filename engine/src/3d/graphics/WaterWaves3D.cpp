#include "haylen/3d/graphics/WaterWaves3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <format>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "haylen/math/Math.hpp"

namespace haylen::graphics3d {

// Each wave takes the constants that `math::GerstnerWaves3D` derives: its wave number and frequency in the first row, and its amplitude, how far it moves the water along, its phase and how much it lifts the normal at its crests in the second.
void WaterWaves3D::write(Material3D& material, const math::GerstnerWaves3D& waves, float time, const math::DVec3& origin) {
    const std::span<const math::GerstnerWaves3D::Wave> list = waves.getWaves();
    if (list.size() > kMaxWaves) {
        throw std::invalid_argument(std::format("The water surface draws at most {} waves, while the waves hold {}.", kMaxWaves, list.size()));
    }

    if (!std::isfinite(time)) {
        throw std::invalid_argument("The time of the waves must be a finite number of seconds.");
    }

    if (!origin.isFinite()) {
        throw std::invalid_argument("The origin of the waves must be a finite place.");
    }

    const graphics::Shader& shader = material.getOptions().shader;
    const std::array<std::string_view, 5> names{"water_waves", "water_count", "water_surface", "water_ripples", "water_cells"};
    if (!shader.isValid() || std::ranges::any_of(names, [&shader](std::string_view name) { return shader.findUniform(name) == nullptr; })) {
        throw std::invalid_argument("Only a material with the water surface shader of \"graphics3d.surfaceShader\" takes waves of water.");
    }

    const float previous = readPreviousTime(material, time);
    const auto count = static_cast<float>(list.size());
    std::array<float, kMaxWaves * kRowsPerWave * 4> rows{};
    for (std::size_t index = 0; index < list.size(); ++index) {
        const math::GerstnerWaves3D::Wave& wave = list[index];
        const math::Vec2 direction = wave.direction.getNormalized();
        const float number = math::Math::kTau / wave.wavelength;
        const float frequency = std::sqrt(math::Math::kStandardGravity * number);
        const float sharpness = wave.amplitude > 0.0F ? wave.steepness / (number * wave.amplitude * count) : 0.0F;
        float* row = rows.data() + index * kRowsPerWave * 4;
        row[0] = direction.x;
        row[1] = direction.y;
        row[2] = number;
        row[3] = frequency;
        row[4] = wave.amplitude;
        row[5] = sharpness * wave.amplitude;
        row[6] = wave.phase + static_cast<float>(std::fmod(static_cast<double>(number) * (static_cast<double>(direction.x) * origin.x + static_cast<double>(direction.y) * origin.z), kTurn));
        row[7] = sharpness * number * wave.amplitude;
    }

    // The fourth number of the count tells a later write that the time of this one is its time before.
    const std::array<float, 4> header{count, time, previous, 1.0F};
    material.set("water_count", header);
    material.set("water_waves", rows);
    writePlace(material, origin);
}

// The phases of the ripples repeat with every turn, and the noise takes the whole cells apart from the rest, whose sum would lose the place inside a cell far from the zero.
void WaterWaves3D::writePlace(Material3D& material, const math::DVec3& origin) {
    const auto size = static_cast<double>(std::max(readRow(material, "water_surface")[2], 1e-3F));
    const double across = origin.x / size;
    const double along = origin.z / size;
    std::array<float, kRipples.size()> ripples{};
    for (std::size_t index = 0; index < kRipples.size(); ++index) {
        ripples[index] = static_cast<float>(std::fmod(across * static_cast<double>(kRipples[index].x) + along * static_cast<double>(kRipples[index].y), kTurn));
    }

    std::array<float, kFoamCells.size() * 4> cells{};
    for (std::size_t index = 0; index < kFoamCells.size(); ++index) {
        const double cellAcross = across * static_cast<double>(kFoamCells[index]);
        const double cellAlong = along * static_cast<double>(kFoamCells[index]);
        cells[index * 4] = static_cast<float>(std::floor(cellAcross));
        cells[index * 4 + 1] = static_cast<float>(std::floor(cellAlong));
        cells[index * 4 + 2] = static_cast<float>(cellAcross - std::floor(cellAcross));
        cells[index * 4 + 3] = static_cast<float>(cellAlong - std::floor(cellAlong));
    }

    material.set("water_ripples", ripples);
    material.set("water_cells", cells);
}

float WaterWaves3D::readPreviousTime(const Material3D& material, float time) {
    const std::array<float, 4> header = readRow(material, "water_count");
    return header[3] > 0.5F ? header[1] : time;
}

std::array<float, 4> WaterWaves3D::readRow(const Material3D& material, std::string_view name) {
    const graphics::Shader& shader = material.getOptions().shader;
    const graphics::Shader::Uniform* uniform = shader.findUniform(name);
    const std::vector<graphics::Shader::Block>& blocks = shader.getBlocks();
    std::size_t start = uniform->offset;
    for (std::size_t index = 0; index < uniform->block; ++index) {
        start += blocks[index].size;
    }

    const std::span<const std::byte> bytes = material.getUniformBytes();
    std::array<float, 4> row{};
    std::memcpy(row.data(), bytes.data() + start, sizeof(row));
    return row;
}

} // namespace haylen::graphics3d
