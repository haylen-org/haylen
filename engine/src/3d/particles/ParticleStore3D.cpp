#include "3d/particles/ParticleStore3D.hpp"

#include <algorithm>
#include <cstring>

namespace haylen::particles3d {

template <typename Visit> void ParticleStore3D::forEachArray(Visit&& visit) {
    visit(positions);
    visit(velocities);
    visit(ages);
    visit(lifetimes);
    visit(startSizes);
    visit(endSizes);
    visit(rotations);
    visit(spins);
    visit(radial);
    visit(tangential);
    visit(tints);
    visit(aspects);
    visit(frames);
    visit(flags);
    visit(axes);
    visit(held);
    visit(trailCounts);
}

// The oldest particles stay when the room gets smaller than their count.
void ParticleStore3D::configure(const Features& used, std::size_t capacity) {
    const std::size_t count = std::min(size(), capacity);
    // clang-format off
    const auto follow = [count, capacity](auto& values, bool kept, auto neutral) {
        if (!kept) {
            values.clear();
            values.shrink_to_fit();
            return;
        }

        values.resize(count, neutral);
        values.reserve(capacity);
    };
    // clang-format on
    follow(positions, true, math::Vec3{});
    follow(velocities, true, math::Vec3{});
    follow(ages, true, 0.0F);
    follow(lifetimes, true, 1.0F);
    follow(startSizes, true, 0.0F);
    follow(endSizes, true, 0.0F);
    follow(rotations, true, 0.0F);
    follow(spins, true, 0.0F);
    follow(radial, true, 0.0F);
    follow(tangential, true, 0.0F);
    follow(tints, used.tints, math::Color::white());
    follow(aspects, used.aspects, 1.0F);
    follow(frames, used.frames, std::uint32_t{0});
    follow(flags, used.flags, std::uint8_t{0});
    follow(axes, used.axes, math::Vec3::up());
    follow(held, used.held, std::uint32_t{0});
    if (used.trailLength != features.trailLength) {
        trailCounts.clear();
    }

    follow(trailCounts, used.trailLength > 0, std::uint16_t{0});
    trails.resize(count * used.trailLength);
    trails.reserve(capacity * used.trailLength);
    features = used;
}

void ParticleStore3D::clear() noexcept {
    forEachArray([](auto& values) { values.clear(); });
    trails.clear();
}

void ParticleStore3D::removeExpired() {
    const std::size_t count = size();
    const std::size_t trailLength = features.trailLength;
    std::size_t kept = 0;
    for (std::size_t index = 0; index < count; ++index) {
        if (isExpired(index)) {
            continue;
        }

        if (kept != index) {
            // clang-format off
            forEachArray([kept, index](auto& values) {
                if (!values.empty()) {
                    values[kept] = values[index];
                }
            });
            // clang-format on
            std::copy_n(trails.begin() + static_cast<std::ptrdiff_t>(index * trailLength), trailLength, trails.begin() + static_cast<std::ptrdiff_t>(kept * trailLength));
        }

        ++kept;
    }

    // clang-format off
    forEachArray([kept](auto& values) {
        if (!values.empty()) {
            values.resize(kept);
        }
    });
    // clang-format on
    trails.resize(kept * trailLength);
}

void ParticleStore3D::shiftOrigin(const math::DVec3& offset) noexcept {
    // clang-format off
    const auto move = [&offset](math::Vec3 position) {
        return offset.rebase(position);
    };
    // clang-format on
    std::ranges::transform(positions, positions.begin(), move);
    std::ranges::transform(trails, trails.begin(), move);
}

void ParticleStore3D::sampleTrails(std::size_t points) {
    const std::size_t trailLength = features.trailLength;
    for (std::size_t index = 0; index < size(); ++index) {
        math::Vec3* block = trails.data() + index * trailLength;
        const math::Vec3 last = trailCounts[index] > 0 ? block[0] : positions[index];
        std::memmove(block + points, block, (trailLength - points) * sizeof(math::Vec3));
        for (std::size_t point = 0; point < points; ++point) {
            block[point] = math::Vec3::lerp(positions[index], last, static_cast<float>(point) / static_cast<float>(points));
        }

        trailCounts[index] = static_cast<std::uint16_t>(std::min(trailCounts[index] + points, trailLength));
    }
}

} // namespace haylen::particles3d
