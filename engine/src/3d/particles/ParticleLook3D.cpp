#include "3d/particles/ParticleLook3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace haylen::particles3d {

float ParticleLook3D::getSize(const EmitterConfig3D& config, const ParticleStore3D& store, std::size_t index) noexcept {
    const float life = store.getLife(index);
    const float eased = config.sizeCurve.isLinear() ? life : config.sizeCurve.apply(life);
    return std::max(store.startSizes[index] + (store.endSizes[index] - store.startSizes[index]) * eased, 0.0F);
}

math::Vec2 ParticleLook3D::getExtent(const EmitterConfig3D& config, const ParticleStore3D& store, std::size_t index) noexcept {
    const float size = getSize(config, store, index);
    return {store.aspects.empty() ? size : size * store.aspects[index], size};
}

float ParticleLook3D::getRotation(const EmitterConfig3D& config, const ParticleStore3D& store, std::size_t index) noexcept {
    const float angle = store.rotations[index];
    return config.rotationStep > 0.0F ? std::round(angle / config.rotationStep) * config.rotationStep : angle;
}

math::Vec3 ParticleLook3D::getVelocity(const EmitterConfig3D& config, const ParticleStore3D& store, std::size_t index) noexcept {
    return store.velocities[index] * easeDown(config.speedCurve, store.getLife(index));
}

float ParticleLook3D::easeDown(const std::optional<math::EasingCurve>& curve, float life) noexcept {
    return curve ? 1.0F - curve->apply(life) : 1.0F;
}

math::Color ParticleLook3D::blend(std::span<const math::Color> colors, float share) noexcept {
    if (colors.size() == 1) {
        return colors.front();
    }

    const float scaled = std::clamp(share, 0.0F, 1.0F) * static_cast<float>(colors.size() - 1);
    const auto index = std::min(static_cast<std::size_t>(scaled), colors.size() - 2);
    return math::Color::lerp(colors[index], colors[index + 1], scaled - static_cast<float>(index));
}

math::Color ParticleLook3D::blend(std::span<const math::Color> colors, std::span<const float> times, float share) noexcept {
    if (times.empty()) {
        return blend(colors, share);
    }

    const auto after = static_cast<std::size_t>(std::ranges::upper_bound(times, share) - times.begin());
    if (after == 0) {
        return colors.front();
    }

    if (after == colors.size()) {
        return colors.back();
    }

    const std::size_t before = after - 1;
    return math::Color::lerp(colors[before], colors[after], (share - times[before]) / (times[after] - times[before]));
}

void ParticleLook3D::checkTimes(std::span<const float> times, std::size_t colors) {
    if (times.empty()) {
        return;
    }

    const bool inside = std::ranges::all_of(times, [](float time) { return time >= 0.0F && time <= 1.0F; });
    if (times.size() != colors || !inside || !std::ranges::is_sorted(times)) {
        throw std::invalid_argument("Particle color times need one time from 0 to 1 for each color, in growing order.");
    }
}

math::Color ParticleLook3D::getColorAt(const EmitterConfig3D& config, float life) noexcept {
    const std::vector<math::Color>& colors = config.colors;
    const std::vector<float>& times = config.colorTimes;
    if (config.colorBlend != EmitterConfig3D::ColorBlend::Steps) {
        return blend(colors, times, life);
    }

    const std::size_t count = colors.size();
    if (times.empty()) {
        return colors[std::min(static_cast<std::size_t>(life * static_cast<float>(count)), count - 1)];
    }

    const auto after = static_cast<std::size_t>(std::ranges::upper_bound(times, life) - times.begin());
    return colors[after > 0 ? after - 1 : 0];
}

math::Color ParticleLook3D::getColor(const EmitterConfig3D& config, const ParticleStore3D& store, std::size_t index) noexcept {
    const math::Color color = getColorAt(config, store.getLife(index));
    return store.tints.empty() ? color : color * store.tints[index];
}

math::Vec4 ParticleLook3D::getFrame(const EmitterConfig3D& config, const ParticleStore3D& store, std::span<const math::Vec4> frames, std::size_t index) noexcept {
    using Mode = EmitterConfig3D::FrameMode;
    if (frames.empty()) {
        return {};
    }

    const std::size_t count = frames.size();
    const auto played = static_cast<std::size_t>(std::min(store.ages[index] * config.frameRate, 1.0e9F));
    switch (config.frameMode) {
    case Mode::OverLife:
        return frames[std::min(static_cast<std::size_t>(store.getLife(index) * static_cast<float>(count)), count - 1)];
    case Mode::Loop:
        return frames[played % count];
    case Mode::LoopRandomStart:
        return frames[(store.frames[index] + played) % count];
    case Mode::Random:
        return frames[store.frames[index] % count];
    }

    return frames.front();
}

// An additive, a subtractive or a multiplied light adds up to the same in any order, and an opaque surface hides by its depth.
bool ParticleLook3D::covers(graphics3d::Material3D::Blend blend) noexcept {
    using Blend = graphics3d::Material3D::Blend;
    return blend == Blend::Normal || blend == Blend::Premultiplied || blend == Blend::Custom;
}

// An emitter without materials draws with a blended one of its own.
bool ParticleLook3D::sorts(const EmitterConfig3D& config) noexcept {
    if (config.particleOrder != EmitterConfig3D::ParticleOrder::FarthestFirst) {
        return false;
    }

    if (config.materials.empty()) {
        return covers(config.blend);
    }

    // clang-format off
    return std::ranges::any_of(config.materials, [](const graphics3d::Material3D& material) {
        const graphics3d::Material3D::Options& options = material.getOptions();
        return options.alphaMode == graphics3d::Material3D::AlphaMode::Blend && covers(options.blend);
    });
    // clang-format on
}

void ParticleLook3D::cutFrames(const EmitterConfig3D& config, std::vector<math::Vec4>& frames) {
    frames.clear();
    const EmitterConfig3D::FrameGrid& grid = config.frameGrid;
    if (grid.columns > 0) {
        const math::Vec2 cell{1.0F / static_cast<float>(grid.columns), 1.0F / static_cast<float>(grid.rows)};
        const int count = grid.count > 0 ? grid.count : grid.columns * grid.rows;
        for (int index = 0; index < count; ++index) {
            frames.push_back({static_cast<float>(index % grid.columns) * cell.x, static_cast<float>(index / grid.columns) * cell.y, cell.x, cell.y});
        }

        return;
    }

    for (const math::Rect2D& frame : config.frames) {
        const math::Vec2 size = config.texture.getSize();
        frames.push_back({frame.x / size.x, frame.y / size.y, frame.width / size.x, frame.height / size.y});
    }
}

} // namespace haylen::particles3d
