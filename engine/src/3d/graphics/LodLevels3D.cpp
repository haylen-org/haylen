#include "3d/graphics/LodLevels3D.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace haylen::graphics3d {

void LodLevels3D::reset() noexcept {
    states.clear();
}

void LodLevels3D::begin(const Frame& value) noexcept {
    frame = value;
    changing = false;
}

std::uint32_t LodLevels3D::getLevel(const Instance& instance, std::uint32_t start) const noexcept {
    return instance.slot < states.size() && isKnown(states[instance.slot], instance) ? states[instance.slot].level : start;
}

LodLevels3D::Shown LodLevels3D::choose(const Instance& instance, std::uint32_t wanted, bool jumps) {
    if (instance.slot >= states.size()) {
        states.resize(static_cast<std::size_t>(instance.slot) + 1);
    }

    State& state = states[instance.slot];
    const bool follows = isKnown(state, instance) && frame.continues && !jumps && state.frame + 1 == frame.number;
    if (!follows) {
        state = {.frame = frame.number, .generation = instance.generation, .mesh = instance.mesh, .level = wanted, .leaving = wanted};
        return show(state, wanted);
    }

    // A change ends before the next one starts, so no more than two levels ever draw.
    state.frame = frame.number;
    state.left = frame.duration > 0.0F ? std::max(state.left - frame.seconds / frame.duration, 0.0F) : 0.0F;
    return show(state, state.left > 0.0F ? state.level : wanted);
}

LodLevels3D::Shown LodLevels3D::change(const Instance& instance, std::uint32_t level, bool fades) {
    State& state = states[instance.slot];
    state.leaving = state.level;
    state.level = level;
    state.left = fades ? 1.0F : 0.0F;
    return show(state, level);
}

LodLevels3D::Shown LodLevels3D::show(const State& state, std::uint32_t wanted) noexcept {
    const bool fades = state.left > 0.0F;
    changing = changing || fades || wanted != state.level;
    const int step = fades ? std::clamp(1 + static_cast<int>((1.0F - state.left) * static_cast<float>(kSteps - 1)), 1, kSteps - 1) : 0;
    return {.level = state.level, .leaving = fades ? state.leaving : state.level, .step = step, .wanted = wanted};
}

bool LodLevels3D::isKnown(const State& state, const Instance& instance) noexcept {
    return state.frame != 0 && state.generation == instance.generation && state.mesh == instance.mesh;
}

bool LodLevels3D::isChanging() const noexcept {
    return changing;
}

std::vector<LodLimit3D> LodLevels3D::measure(std::span<const MeshData3D::Submesh> submeshes, std::span<const MeshData3D::Lod> lods) {
    // clang-format off
    const auto countTriangles = [](std::span<const MeshData3D::Submesh> level) {
        return std::accumulate(level.begin(), level.end(), std::uint64_t{0}, [](std::uint64_t sum, const MeshData3D::Submesh& submesh) { return sum + submesh.indexCount / 3; });
    };
    // clang-format on
    std::vector<LodLimit3D> limits;
    limits.reserve(lods.size());
    std::uint64_t triangles = countTriangles(submeshes);
    for (const MeshData3D::Lod& lod : lods) {
        limits.push_back({.screenSize = lod.screenSize, .crowding = std::sqrt(static_cast<float>(lod.trianglesBefore != 0 ? lod.trianglesBefore : triangles) / kCircleShare), .error = lod.error});
        triangles = countTriangles(lod.submeshes);
    }

    return limits;
}

std::uint32_t LodLevels3D::pick(std::span<const LodLimit3D> limits, const Sight& sight, std::uint32_t current) noexcept {
    const float spread = std::sqrt(sight.trianglePixels);
    // clang-format off
    return pickLevel(limits, sight.share, current, [&sight, spread](const LodLimit3D& limit) {
        return limit.error > 0.0F ? std::min(limit.crowding * spread, kErrorPixels / limit.error) / sight.pixels : limit.screenSize;
    });
    // clang-format on
}

std::uint32_t LodLevels3D::pick(std::span<const float> screenSizes, float share, std::uint32_t current) noexcept {
    return pickLevel(screenSizes, share, current, [](float size) { return size; });
}

template <typename Level, typename GetSize> std::uint32_t LodLevels3D::pickLevel(std::span<const Level> levels, float share, std::uint32_t current, const GetSize& getSize) noexcept {
    auto level = std::min<std::size_t>(current, levels.size());
    while (level < levels.size() && share < getSize(levels[level]) * (1.0F - kMargin)) {
        ++level;
    }

    while (level > 0 && share > getSize(levels[level - 1]) * (1.0F + kMargin)) {
        --level;
    }

    return static_cast<std::uint32_t>(level);
}

} // namespace haylen::graphics3d
