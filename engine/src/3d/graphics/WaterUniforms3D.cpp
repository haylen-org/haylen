#include "3d/graphics/WaterUniforms3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <format>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "3d/graphics/WaterFlow3D.hpp"
#include "haylen/3d/graphics/PostMaterial3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "math/WavePhase.hpp"

namespace haylen::graphics3d {

void WaterUniforms3D::checkShader(const Material3D& material) {
    const graphics::Shader& shader = material.getOptions().shader;
    const std::array<std::string_view, 16> names{"water_waves", "water_count", "water_pushers", "water_surface", "water_time", "water_ripples", "water_cells", "water_exclusions", "water_detail", "water_cascades", "water_layers", "water_wake", "water_flow", "water_flow_place", "water_reflection", "water_mirrors"};
    if (!shader.isValid() || std::ranges::any_of(names, [&shader](std::string_view name) { return shader.findUniform(name) == nullptr; })) {
        throw std::invalid_argument("The water of a world needs a material with the water surface shader of \"graphics3d.surfaceShader\", such as the one that \"graphics3d.newMaterial\" makes with the preset \"water\".");
    }
}

void WaterUniforms3D::checkWaves(const math::GerstnerWaves3D& waves) {
    if (waves.getWaves().size() > Water3D::kMaxWaves) {
        throw std::invalid_argument(std::format("The water surface draws at most {} waves, while the waves hold {}.", Water3D::kMaxWaves, waves.getWaves().size()));
    }
}

void WaterUniforms3D::checkPushers(std::span<const Water3D::Pusher> pushers) {
    if (pushers.size() > Water3D::kMaxPushers) {
        throw std::invalid_argument(std::format("The water surface takes at most {} pushers, while the list holds {}.", Water3D::kMaxPushers, pushers.size()));
    }

    for (const Water3D::Pusher& pusher : pushers) {
        if (!pusher.center.isFinite() || !std::isfinite(pusher.radius) || !std::isfinite(pusher.depth) || pusher.radius <= 0.0F || pusher.depth < 0.0F) {
            throw std::invalid_argument("A pusher of the water needs a finite center, a radius above 0 and a depth of 0 or more.");
        }
    }
}

void WaterUniforms3D::checkExclusions(std::span<const math::Obb3D> boxes) {
    if (boxes.size() > Water3D::kMaxExclusions) {
        throw std::invalid_argument(std::format("The water surface cuts away at most {} boxes, while the list holds {}.", Water3D::kMaxExclusions, boxes.size()));
    }

    for (const math::Obb3D& box : boxes) {
        const math::Vec3 half = box.halfExtents;
        const float turn = box.rotation.getLength();
        const bool finite = box.center.isFinite() && half.isFinite() && std::isfinite(turn);
        if (!finite || turn <= 0.0F || half.x <= 0.0F || half.y <= 0.0F || half.z <= 0.0F) {
            throw std::invalid_argument("A box that keeps the water out needs a finite center and rotation and half extents above zero.");
        }
    }
}

// Each wave takes the constants that `math::GerstnerWaves3D` derives: its wave number and frequency in the first row, and its amplitude, how far it moves the water along, its phase and how much it lifts the normal at its crests in the second. The phases hold the whole spans of the time that passed and the shader counts the seconds since the last one, so its floats keep the waves on those of the physics however long an app runs.
void WaterUniforms3D::writeWaves(Material3D& material, const math::GerstnerWaves3D& waves, double time, double previous, const math::DVec3& origin) {
    const double passed = std::floor(time / kWaveSpan) * kWaveSpan;
    const std::span<const math::GerstnerWaves3D::Wave> list = waves.getWaves();
    const auto count = static_cast<float>(list.size());
    std::array<float, Water3D::kMaxWaves * kRowsPerWave * 4> rows{};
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
        row[6] = math::WavePhase::at(wave.phase, frequency, passed) + static_cast<float>(std::fmod(static_cast<double>(number) * (static_cast<double>(direction.x) * origin.x + static_cast<double>(direction.y) * origin.z), kTurn));
        row[7] = sharpness * number * wave.amplitude;
    }

    material.set("water_count", std::array{count, static_cast<float>(time - passed), static_cast<float>(previous - passed), 0.0F});
    material.set("water_waves", rows);
    material.set("water_time", std::array{static_cast<float>(time - passed), 0.0F, 0.0F, 0.0F});
    writePlace(material, passed, origin);
}

// The phases of the ripples repeat with every turn, and the noise takes the whole cells apart from the rest, whose sum would lose the place inside a cell far from the zero.
void WaterUniforms3D::writePlace(Material3D& material, double passed, const math::DVec3& origin) {
    std::array<float, 4> surface{};
    read(material, "water_surface", surface);
    const auto size = static_cast<double>(std::max(surface[2], 1e-3F));
    const double across = origin.x / size;
    const double along = origin.z / size;
    const double travel = passed * static_cast<double>(surface[3]) / size;
    std::array<float, kRipples.size()> ripples{};
    for (std::size_t index = 0; index < kRipples.size(); ++index) {
        ripples[index] = static_cast<float>(std::fmod(across * static_cast<double>(kRipples[index].x) + along * static_cast<double>(kRipples[index].y) + travel * kRippleTravels[index], kTurn));
    }

    std::array<float, kFoamCells.size() * 4> cells{};
    for (std::size_t index = 0; index < kFoamCells.size(); ++index) {
        const double cellAcross = across * static_cast<double>(kFoamCells[index]) + travel * kFoamTravels[index];
        const double cellAlong = along * static_cast<double>(kFoamCells[index]) + travel * kFoamTravels[index] * kFoamSlant;
        cells[index * 4] = static_cast<float>(std::floor(cellAcross));
        cells[index * 4 + 1] = static_cast<float>(std::floor(cellAlong));
        cells[index * 4 + 2] = static_cast<float>(cellAcross - std::floor(cellAcross));
        cells[index * 4 + 3] = static_cast<float>(cellAlong - std::floor(cellAlong));
    }

    material.set("water_ripples", ripples);
    material.set("water_cells", cells);
}

void WaterUniforms3D::read(const Material3D& material, std::string_view name, std::span<float> values) {
    const graphics::Shader& shader = material.getOptions().shader;
    const graphics::Shader::Uniform* uniform = shader.findUniform(name);
    const std::vector<graphics::Shader::Block>& blocks = shader.getBlocks();
    std::size_t start = uniform->offset;
    for (std::size_t index = 0; index < uniform->block; ++index) {
        start += blocks[index].size;
    }

    std::memcpy(values.data(), material.getUniformBytes().data() + start, values.size_bytes());
}

void WaterUniforms3D::copyWaves(const Material3D& material, PostMaterial3D& target) {
    struct Uniform {
        std::string_view name;
        std::size_t rows = 1;
    };
    static constexpr std::array<Uniform, 8> kUniforms{{{"water_count"}, {"water_waves", Water3D::kMaxWaves * kRowsPerWave}, {"water_grid"}, {"water_pushers", Water3D::kMaxPushers}, {"water_detail"}, {"water_cascades", 3}, {"water_layers"}, {"water_wake", 2}}};
    std::array<float, Water3D::kMaxWaves * kRowsPerWave * 4> storage{};
    for (const Uniform& uniform : kUniforms) {
        const std::span<float> values = std::span(storage).first(uniform.rows * 4);
        read(material, uniform.name, values);
        target.set(uniform.name, values);
    }

    for (const std::string_view name : {"water_displacement", "water_wake_heights"}) {
        target.setTexture(name, material.getTexture(name));
    }
}

// The water lies flat, so a pusher needs its place on the plane alone, and a place without one holds the radius 0.
void WaterUniforms3D::writePushers(Material3D& material, std::span<const Water3D::Pusher> pushers) {
    std::array<float, Water3D::kMaxPushers * 4> rows{};
    for (std::size_t index = 0; index < pushers.size(); ++index) {
        const Water3D::Pusher& pusher = pushers[index];
        rows[index * 4] = pusher.center.x;
        rows[index * 4 + 1] = pusher.center.z;
        rows[index * 4 + 2] = pusher.radius;
        rows[index * 4 + 3] = pusher.depth;
    }

    material.set("water_pushers", rows);
}

// Each box takes three rows that turn a point of the world into the box, along its axes and divided by its half extents, so the box spans -1 to 1 on each axis.
void WaterUniforms3D::writeExclusions(Material3D& material, std::span<const math::Obb3D> boxes) {
    std::array<float, Water3D::kMaxExclusions * kRowsPerBox * 4> rows{};
    for (std::size_t index = 0; index < boxes.size(); ++index) {
        const math::Obb3D& box = boxes[index];
        const math::Vec3 half = box.halfExtents;
        const math::Quat rotation = box.rotation.getNormalized();
        const std::array axes{rotation.rotate({1.0F, 0.0F, 0.0F}) / half.x, rotation.rotate({0.0F, 1.0F, 0.0F}) / half.y, rotation.rotate({0.0F, 0.0F, 1.0F}) / half.z};
        for (std::size_t axis = 0; axis < kRowsPerBox; ++axis) {
            float* row = rows.data() + (index * kRowsPerBox + axis) * 4;
            row[0] = axes[axis].x;
            row[1] = axes[axis].y;
            row[2] = axes[axis].z;
            row[3] = -math::Vec3::dot(axes[axis], box.center);
        }
    }

    material.set("water_exclusion_count", std::array{static_cast<float>(boxes.size()), 0.0F, 0.0F, 0.0F});
    material.set("water_exclusions", rows);
}

// A square repeats, so the place of the origin inside it is all that the shader needs, and the first wave of a square lies at the middle of its first texel.
void WaterUniforms3D::writeDetail(Material3D& material, std::span<const float, 3> lengths, int texels, const math::DVec3& origin) {
    std::array<float, 12> cascades{};
    for (std::size_t index = 0; texels > 0 && index < lengths.size(); ++index) {
        const auto length = static_cast<double>(lengths[index]);
        const double middle = 0.5 / static_cast<double>(texels);
        const double across = origin.x / length;
        const double along = origin.z / length;
        cascades[index * 4] = 1.0F / lengths[index];
        cascades[index * 4 + 1] = static_cast<float>(across - std::floor(across) + middle);
        cascades[index * 4 + 2] = static_cast<float>(along - std::floor(along) + middle);
        cascades[index * 4 + 3] = static_cast<float>(texels) / lengths[index];
    }

    material.set("water_detail", std::array{texels > 0 ? 1.0F : 0.0F, 0.0F, 0.0F, 0.0F});
    material.set("water_cascades", cascades);
}

void WaterUniforms3D::writeFlow(Material3D& material, const WaterFlow3D& flow) {
    const math::Vec2 velocity = flow.getVelocity();
    if (flow.getMap()) {
        material.setTexture("water_flow_map", *flow.getMap());
    }

    material.set("water_flow", std::array{velocity.x, velocity.y, flow.isFlowing() ? 1.0F : 0.0F, flow.getMap() ? 1.0F : 0.0F});
    material.set("water_flow_place", flow.getPlace());
}

} // namespace haylen::graphics3d
