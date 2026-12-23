#include "3d/graphics/LiveProbes3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>

#include "3d/graphics/TraceScene3D.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics3d {

LiveProbes3D::LiveProbes3D(graphics::Device& graphics, const std::array<int, 3>& gridCounts) : counts(gridCounts) {
    state = graphics.createBuffer(static_cast<std::size_t>(getTotal()) * ProbeRays3D::kProbeBytes, {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-live-probes3d", .announcesLoss = false});
}

void LiveProbes3D::follow(const lighting3d::LightProbeGrid3D& grid, const math::DVec3& place, std::uint64_t refreshes, const World& world) {
    scene = world.scene;
    const TraceScene3D::Lights& lights = scene->getLights(world.lightList);
    settings.lights = {static_cast<std::int32_t>(lights.first), static_cast<std::int32_t>(lights.count), 0, static_cast<std::int32_t>(lights.surrounding)};
    const Subject found{
        .rotation = grid.rotation,
        .size = grid.size,
        .normalBias = grid.normalBias,
        .blendDistance = grid.blendDistance,
        .farPlane = grid.farPlane,
        .layers = grid.captureLayers,
        .clearColor = grid.clearColor,
        .raysPerProbe = grid.raysPerProbe,
        .hysteresis = grid.hysteresis,
        .refreshes = refreshes,
        .sceneNumber = world.number,
        .sceneRevision = scene->getRevision(),
        .lights = lights.digest,
        .sky = world.sky,
        .irradiance = world.irradiance,
    };

    // A place moves by less than a millimeter when the origin of its world does, so only a longer way counts as a move.
    constexpr double kLeastMove = 1e-3;
    if (subject == found && math::DVec3::distance(origin, place) <= kLeastMove) {
        return;
    }

    // The sequence of the turns goes on while the world keeps changing, since every pass that began it again would look the same way.
    if (isResting()) {
        sequence = 0;
    }

    origin = place;
    subject = found;
    spreading = std::clamp(static_cast<int>(std::ceil(6.0F / (1.0F - grid.hysteresis))), kLeastSpreading, kMostSpreading);
    averaged = 0;

    // clang-format off
    const auto pack = [](math::Vec3 value, float last) { return std::array<float, 4>{value.x, value.y, value.z, last}; };
    // clang-format on

    // The blend distance has the least length that the surfaces read it with.
    constexpr float kLeastBlend = 1e-3F;
    const math::Color clear = grid.clearColor.getLinear();
    settings.middle = pack((place - scene->getOrigin()).toVec3(), grid.farPlane);
    settings.right = pack(grid.rotation.rotate({1.0F, 0.0F, 0.0F}), grid.normalBias);
    settings.up = pack(grid.rotation.rotate({0.0F, 1.0F, 0.0F}), 1.0F / std::max(grid.blendDistance, kLeastBlend));
    settings.back = pack(grid.rotation.rotate({0.0F, 0.0F, 1.0F}), passes > 0 ? 1.0F : 0.0F);
    settings.size = pack(grid.size * 0.5F, 0.0F);
    settings.counts = {counts[0], counts[1], counts[2], grid.raysPerProbe};
    settings.clear = {clear.r, clear.g, clear.b, 0.0F};
    settings.irradiance = world.irradiance;
    settings.run[3] = std::bit_cast<std::int32_t>(grid.captureLayers);
    settings.sky = {};
    if (world.sky) {
        settings.skyTurn = world.sky->turn;
        settings.sky = {world.sky->light, 0.0F, world.sky->level, 1.0F};
    }
}

int LiveProbes3D::plan(ProbeRays3D& rays, int most, bool repeats) {
    const int perProbe = subject->raysPerProbe;
    int sent = 0;
    while (!isResting() && rays.hasRoom() && most - sent >= perProbe) {
        if (cursor == 0) {
            startPass();
        }

        const int probes = std::min({getTotal() - cursor, (most - sent) / perProbe, ProbeRays3D::kMostRunRays / perProbe});
        settings.run[0] = cursor;
        settings.run[1] = probes;
        settings.run[2] = static_cast<std::int32_t>(scene->getRoot());
        rays.add(settings, *scene, subject->sky ? subject->sky->cube : gpu::Device::Image{}, getState());
        changed = changed.isEmpty() ? Changed{.first = cursor, .end = cursor + probes} : Changed{.first = std::min(changed.first, cursor), .end = std::max(changed.end, cursor + probes)};
        cursor += probes;
        sent += probes * perProbe;
        if (cursor < getTotal()) {
            continue;
        }

        finishPass();
        if (!repeats) {
            break;
        }
    }

    return sent;
}

// The first pass takes its light whole. The light that shows follows the first passes as their mean, then a change by the hysteresis of the grid, and at the end it averages the passes over a window that grows with them, so it comes to rest without a step.
void LiveProbes3D::startPass() noexcept {
    const float steady = 1.0F - subject->hysteresis;
    const bool spreads = spreading > 0;
    const float share = spreads ? std::max(steady, 2.0F / static_cast<float>(passes + 2)) : 1.0F / (1.0F / steady + static_cast<float>(averaged));
    settings.shares = {kFastShare, share, spreads ? 1.0F : 0.0F, passes == 0 ? 1.0F : 0.0F};
    settings.back[3] = passes > 0 ? 1.0F : 0.0F;
    settings.turn = getTurn(sequence);
    settings.pass[0] = static_cast<std::int32_t>(sequence);
}

void LiveProbes3D::finishPass() noexcept {
    cursor = 0;
    ++sequence;
    passes = std::min(passes + 1, kMostSpreading);
    if (spreading > 0) {
        --spreading;
    } else {
        ++averaged;
    }
}

void LiveProbes3D::touch() noexcept {
    changed = {.first = 0, .end = getTotal()};
}

LiveProbes3D::Changed LiveProbes3D::takeChanged() noexcept {
    const Changed taken = changed;
    changed = {};
    return taken;
}

// The three numbers of a turn step by the powers of the inverse of the root of `x^4 = x + 1`, which spread points over a cube evenly at any count.
std::array<float, 4> LiveProbes3D::getTurn(std::uint32_t number) noexcept {
    constexpr std::array<double, 3> kSteps{0.8191725133961645, 0.6710436067037893, 0.5497004779019703};
    std::array<double, 3> place{};
    for (std::size_t axis = 0; axis < place.size(); ++axis) {
        place[axis] = std::fmod(0.5 + static_cast<double>(number) * kSteps[axis], 1.0);
    }

    const double first = std::sqrt(1.0 - place[0]);
    const double second = std::sqrt(place[0]);
    const double around = 2.0 * std::numbers::pi * place[1];
    const double along = 2.0 * std::numbers::pi * place[2];
    return {static_cast<float>(first * std::sin(around)), static_cast<float>(first * std::cos(around)), static_cast<float>(second * std::sin(along)), static_cast<float>(second * std::cos(along))};
}

} // namespace haylen::graphics3d
