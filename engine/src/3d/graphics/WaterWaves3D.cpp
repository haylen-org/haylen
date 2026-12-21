#include "haylen/3d/graphics/WaterWaves3D.hpp"

#include <array>
#include <cmath>
#include <cstring>
#include <format>
#include <span>
#include <stdexcept>
#include <vector>

#include "haylen/math/Math.hpp"

namespace haylen::graphics3d {

// Each wave takes the constants that `math::GerstnerWaves3D` derives: its wave number and frequency in the first row, and its amplitude, how far it moves the water along, its phase and how much it lifts the normal at its crests in the second.
void WaterWaves3D::write(Material3D& material, const math::GerstnerWaves3D& waves, float time) {
    const std::span<const math::GerstnerWaves3D::Wave> list = waves.getWaves();
    if (list.size() > kMaxWaves) {
        throw std::invalid_argument(std::format("The water surface draws at most {} waves, while the waves hold {}.", kMaxWaves, list.size()));
    }

    if (!std::isfinite(time)) {
        throw std::invalid_argument("The time of the waves must be a finite number of seconds.");
    }

    const graphics::Shader& shader = material.getOptions().shader;
    if (!shader.isValid() || shader.findUniform("water_waves") == nullptr || shader.findUniform("water_count") == nullptr) {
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
        row[6] = wave.phase;
        row[7] = sharpness * number * wave.amplitude;
    }

    // The fourth number of the count tells a later write that the time of this one is its time before.
    const std::array<float, 4> header{count, time, previous, 1.0F};
    material.set("water_count", header);
    material.set("water_waves", rows);
}

float WaterWaves3D::readPreviousTime(const Material3D& material, float time) {
    const graphics::Shader& shader = material.getOptions().shader;
    const graphics::Shader::Uniform* uniform = shader.findUniform("water_count");
    const std::vector<graphics::Shader::Block>& blocks = shader.getBlocks();
    std::size_t start = uniform->offset;
    for (std::size_t index = 0; index < uniform->block; ++index) {
        start += blocks[index].size;
    }

    const std::span<const std::byte> bytes = material.getUniformBytes();
    std::array<float, 4> header{};
    std::memcpy(header.data(), bytes.data() + start, sizeof(header));
    return header[3] > 0.5F ? header[1] : time;
}

} // namespace haylen::graphics3d
