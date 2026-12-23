#include "3d/particles/ParticleLook3D.hpp"

#include <algorithm>
#include <cmath>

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

math::Color ParticleLook3D::getColorAt(const EmitterConfig3D& config, float life) noexcept {
    const std::vector<math::Color>& colors = config.colors;
    const std::size_t count = colors.size();
    const bool steps = config.colorBlend == EmitterConfig3D::ColorBlend::Steps;
    if (config.colorTimes.empty()) {
        return steps ? colors[std::min(static_cast<std::size_t>(life * static_cast<float>(count)), count - 1)] : blend(colors, life);
    }

    const std::vector<float>& times = config.colorTimes;
    const auto after = std::ranges::upper_bound(times, life);
    if (after == times.begin()) {
        return colors.front();
    }

    const auto index = static_cast<std::size_t>(after - times.begin()) - 1;
    if (index + 1 >= count || steps) {
        return colors[index];
    }

    return math::Color::lerp(colors[index], colors[index + 1], (life - times[index]) / (times[index + 1] - times[index]));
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
