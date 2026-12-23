#include "3d/graphics/WaterWake3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "3d/graphics/WaterFlow3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

WaterWake3D::WaterWake3D(WaterKit3D& sharedKit, int side, float area, float seconds, bool settled) : kit(sharedKit), size(side), texel(area / static_cast<float>(side)), life(seconds), simulation(sharedKit.makeWake(side)), fresh(settled) {
    calm = getSettling();
}

void WaterWake3D::advance(double seconds, const math::DVec3& middle, const math::DVec3& origin, std::span<const Water3D::Pusher> pushers, const WaterFlow3D& flow) {
    now.clear();
    for (const Water3D::Pusher& pusher : pushers) {
        now.push_back({.x = origin.x + static_cast<double>(pusher.center.x), .z = origin.z + static_cast<double>(pusher.center.z), .radius = pusher.radius, .depth = pusher.depth});
    }

    const double width = static_cast<double>(texel);
    const std::array<std::int64_t, 2> place{static_cast<std::int64_t>(std::floor(middle.x / width)) - size / 2, static_cast<std::int64_t>(std::floor(middle.z / width)) - size / 2};
    if (!started) {
        started = true;
        corner = place;
        if (!fresh) {
            before = now;
        }
    }

    passed = std::max(seconds, 0.0);
    const bool pushes = now != before;
    if (pushes) {
        calm = 0.0;
    }

    if (!isShown() || !simulation.isReady(kit.getPrograms().getComposer())) {
        return;
    }

    behind = std::min(behind + passed, static_cast<double>(kMaxSteps) * kStep);
    const int count = static_cast<int>(behind / kStep);
    if (count == 0) {
        return;
    }

    // The first step takes what changed, and the others only let the waves run.
    const math::DVec3 moved{static_cast<double>(std::clamp<std::int64_t>(place[0] - corner[0], -size, size)), 0.0, static_cast<double>(std::clamp<std::int64_t>(place[1] - corner[1], -size, size))};
    corner = place;
    writeFlow(origin, flow);
    step(1, count, moved, flow, pushes);
    if (count > 1) {
        step(count - 1, count, {}, flow, false);
    }

    before = now;
    behind -= static_cast<double>(count) * kStep;
    calm += static_cast<double>(count) * kStep;
}

// The flow map counts from the zero of the world, and the texels from the corner of the square.
void WaterWake3D::writeFlow(const math::DVec3& origin, const WaterFlow3D& flow) {
    if (!flow.getMap()) {
        return;
    }

    const std::array<float, 4>& area = flow.getPlace();
    const double width = static_cast<double>(texel);
    const math::Vec2 start{static_cast<float>(static_cast<double>(corner[0]) * width - origin.x), static_cast<float>(static_cast<double>(corner[1]) * width - origin.z)};
    simulation.set("wake_flow_place", std::array{area[0] * texel, area[1] * texel, area[0] * start.x + area[2], area[1] * start.y + area[3]});
    simulation.setTexture("wake_flow", *flow.getMap());
}

void WaterWake3D::step(int count, int stepped, const math::DVec3& moved, const WaterFlow3D& flow, bool pushes) {
    const float seconds = static_cast<float>(kStep);
    const float keep = std::exp(-seconds / life);
    const float carried = seconds / texel;
    const float speed = std::min(kSpeed, kReach * texel / seconds);
    const std::size_t pushing = pushes ? now.size() : 0;
    const std::size_t pushed = pushes ? before.size() : 0;
    std::array<float, 4 * 2 * Water3D::kMaxPushers> rows{};
    for (std::size_t index = 0; index < pushing; ++index) {
        std::ranges::copy(toRow(now[index]), rows.begin() + static_cast<std::ptrdiff_t>(index * 4));
    }

    for (std::size_t index = 0; index < pushed; ++index) {
        std::ranges::copy(toRow(before[index]), rows.begin() + static_cast<std::ptrdiff_t>((Water3D::kMaxPushers + index) * 4));
    }

    simulation.set("wake_step", std::array{seconds, keep, seconds * static_cast<float>(stepped), static_cast<float>(size)});
    simulation.set("wake_shift", std::array{static_cast<float>(moved.x), static_cast<float>(moved.z), flow.getVelocity().x * carried, flow.getVelocity().y * carried});
    simulation.set("wake_counts", std::array{static_cast<float>(pushing), static_cast<float>(pushed), flow.getMap() ? carried : 0.0F, speed * speed * seconds / (texel * texel)});
    simulation.set("wake_pushers", rows);
    simulation.step(kit.getPrograms().getComposer(), count);
}

std::array<float, 4> WaterWake3D::toRow(const Push& push) const noexcept {
    const double width = static_cast<double>(texel);
    const float radius = std::max(push.radius / texel, kSmallestRadius);
    const float share = push.radius / (radius * texel);
    return {static_cast<float>(push.x / width - static_cast<double>(corner[0])), static_cast<float>(push.z / width - static_cast<double>(corner[1])), radius, push.depth * share * share};
}

std::array<float, 8> WaterWake3D::getPlace(const math::DVec3& origin) const noexcept {
    const double area = static_cast<double>(texel) * static_cast<double>(size);
    const double side = static_cast<double>(size);
    const float across = static_cast<float>(origin.x / area - static_cast<double>(corner[0]) / side);
    const float along = static_cast<float>(origin.z / area - static_cast<double>(corner[1]) / side);
    return {static_cast<float>(1.0 / area), across, along, static_cast<float>(side), static_cast<float>(behind), static_cast<float>(behind - passed), texel, isShown() ? 1.0F : 0.0F};
}

} // namespace haylen::graphics3d
