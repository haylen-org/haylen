#include "3d/graphics/LiveProbes3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <numbers>
#include <utility>

#include "3d/graphics/TraceScene3D.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics3d {

LiveProbes3D::LiveProbes3D(graphics::Device& graphics, const std::array<int, 3>& gridCounts) : device(graphics), counts(gridCounts) {
    state = createState();
}

graphics::Buffer LiveProbes3D::createState() const {
    return device.createBuffer(static_cast<std::size_t>(getTotal()) * ProbeRays3D::kProbeBytes, {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-live-probes3d", .announcesLoss = false});
}

// A hemisphere light is the mean of its two colors with half of their difference along its direction, as the harmonics of the first two bands hold them.
std::array<std::array<float, 4>, 9> LiveProbes3D::addSurroundings(std::array<std::array<float, 4>, 9> irradiance, std::span<const lighting3d::Light3D> lights) noexcept {
    using Type = lighting3d::Light3D::Type;
    constexpr float kEven = 0.282095F;
    constexpr float kOdd = 0.488603F;
    for (const lighting3d::Light3D& light : lights) {
        if (!light.visible || (light.type != Type::Ambient && light.type != Type::Hemisphere)) {
            continue;
        }

        lighting3d::Light3D ground = light;
        ground.color = light.type == Type::Hemisphere ? light.groundColor : light.color;
        const math::Color above = light.getLinearColor();
        const math::Color below = ground.getLinearColor();
        const float intensity = light.getStandardIntensity();
        const std::array<float, 3> sum{above.r + below.r, above.g + below.g, above.b + below.b};
        const std::array<float, 3> difference{above.r - below.r, above.g - below.g, above.b - below.b};
        for (std::size_t channel = 0; channel < sum.size(); ++channel) {
            const float along = -0.5F * difference[channel] * intensity / kOdd;
            irradiance[0][channel] += 0.5F * sum[channel] * intensity / kEven;
            irradiance[1][channel] += along * light.direction.y;
            irradiance[2][channel] += along * light.direction.z;
            irradiance[3][channel] += along * light.direction.x;
        }
    }

    return irradiance;
}

std::array<float, 4> LiveProbes3D::pack(math::Vec3 value, float last) noexcept {
    return {value.x, value.y, value.z, last};
}

math::Vec3 LiveProbes3D::getCell(math::Vec3 size) const noexcept {
    return {size.x / static_cast<float>(counts[0] - 1), size.y / static_cast<float>(counts[1] - 1), size.z / static_cast<float>(counts[2] - 1)};
}

void LiveProbes3D::follow(const lighting3d::LightProbeGrid3D& grid, const math::DVec3& place, std::uint64_t refreshes, const World& world) {
    scene = world.scene;
    surroundings = world.surroundings;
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

bool LiveProbes3D::isFar(const Box& from, const Box& to) const noexcept {
    const math::Vec3 cell = getCell(from.size);
    const float angle = math::Quat::angleBetween(from.rotation, to.rotation);
    const auto way = static_cast<float>(math::DVec3::distance(from.middle, to.middle));
    const float farthest = way + angle * from.size.getLength() * 0.5F + (to.size - from.size).getLength() * 0.5F;
    return angle > kMostTurn || farthest > std::min({cell.x, cell.y, cell.z}) * 0.5F;
}

ProbeRays3D::Move LiveProbes3D::makeMove(const Box& from, const Box& to) const {
    ProbeRays3D::Move move{
        .right = pack(to.rotation.rotate({1.0F, 0.0F, 0.0F}), 0.0F),
        .up = pack(to.rotation.rotate({0.0F, 1.0F, 0.0F}), 0.0F),
        .back = pack(to.rotation.rotate({0.0F, 0.0F, 1.0F}), 0.0F),
        .size = pack(to.size * 0.5F, 0.0F),
        .counts = {counts[0], counts[1], counts[2], 0},
        .start = {start[0], start[1], start[2], 0},
        .oldRight = pack(from.rotation.rotate({1.0F, 0.0F, 0.0F}), 0.0F),
        .oldUp = pack(from.rotation.rotate({0.0F, 1.0F, 0.0F}), 0.0F),
        .oldBack = pack(from.rotation.rotate({0.0F, 0.0F, 1.0F}), 0.0F),
        .oldSize = pack(from.size * 0.5F, 0.0F),
        .oldCounts = {counts[0], counts[1], counts[2], 0},
        .oldStart = {start[0], start[1], start[2], 0},
        .way = pack((to.middle - from.middle).toVec3(), kEdgeCells),
        .around = surroundings,
    };
    return move;
}

void LiveProbes3D::moveLight(ProbeRays3D& rays) {
    const Box now{.middle = origin, .rotation = subject->rotation, .size = subject->size};
    if (!held || held->rotation != now.rotation || held->size != now.size) {
        if ((!held || isFar(*held, now)) && rays.hasRoom()) {
            turn(rays, now);
        }

        return;
    }

    const math::Vec3 way = held->rotation.getInverse().rotate((now.middle - held->middle).toVec3());
    const math::Vec3 cell = getCell(held->size);
    const std::array<float, 3> cells{way.x / cell.x, way.y / cell.y, way.z / cell.z};
    std::array<int, 3> moved{};
    for (std::size_t axis = 0; axis < cells.size(); ++axis) {
        const auto count = static_cast<float>(counts[axis]);
        moved[axis] = std::abs(cells[axis]) >= kLeastShift ? static_cast<int>(std::round(std::clamp(cells[axis], -count, count))) : 0;
    }

    if (moved != std::array<int, 3>{} && rays.hasRoom()) {
        shift(rays, moved);
    }
}

// A jump farther than the grid leaves no light of the old place to start from.
void LiveProbes3D::shift(ProbeRays3D& rays, const std::array<int, 3>& cells) {
    const bool jumps = std::abs(cells[0]) >= counts[0] || std::abs(cells[1]) >= counts[1] || std::abs(cells[2]) >= counts[2];
    const Box from = *held;
    if (jumps) {
        held->middle = origin;
    } else {
        const math::Vec3 cell = getCell(from.size);
        const math::Vec3 way{static_cast<float>(cells[0]) * cell.x, static_cast<float>(cells[1]) * cell.y, static_cast<float>(cells[2]) * cell.z};
        held->middle = from.middle + math::DVec3::fromVec3(from.rotation.rotate(way));
    }

    ProbeRays3D::Move move = makeMove(from, *held);
    move.oldCounts[3] = 1;
    move.cells = {cells[0], cells[1], cells[2], 1};
    move.way[3] = jumps ? -std::numeric_limits<float>::max() : kEdgeCells;
    for (std::size_t axis = 0; axis < start.size(); ++axis) {
        start[axis] = (start[axis] + cells[axis] + counts[axis]) % counts[axis];
        move.start[axis] = start[axis];
    }

    rays.add(move, {}, getState());
    touch();
}

// The first light of a grid takes nothing from a state that holds none.
void LiveProbes3D::turn(ProbeRays3D& rays, const Box& now) {
    if (held) {
        std::swap(state, before);
        if (!state.isValid()) {
            state = createState();
        }
    }

    ProbeRays3D::Move move = makeMove(held.value_or(now), now);
    move.way[3] = held ? kEdgeCells : -std::numeric_limits<float>::max();
    move.start = {};
    start = {};
    rays.add(move, held ? before.getGpuBuffer() : gpu::Device::Buffer{}, getState());
    held = now;
    touch();
}

void LiveProbes3D::addChanged(int first, int count) noexcept {
    Changed added{.first = first, .end = first + count};
    if (start != std::array<int, 3>{}) {
        const int layer = counts[0] * counts[2];
        const int lowest = (first / layer - start[1] + counts[1]) % counts[1];
        const int heights = (first + count - 1) / layer - first / layer + 1;
        const bool around = lowest + heights > counts[1];
        added = around ? Changed{.first = 0, .end = getTotal()} : Changed{.first = lowest * layer, .end = (lowest + heights) * layer};
    }

    changed = changed.isEmpty() ? added : Changed{.first = std::min(changed.first, added.first), .end = std::max(changed.end, added.end)};
}

int LiveProbes3D::plan(ProbeRays3D& rays, int most, bool repeats) {
    moveLight(rays);
    if (!held) {
        return 0;
    }

    if (isResting()) {
        before = {};
    }

    const int perProbe = subject->raysPerProbe;
    int sent = 0;
    while (!isResting() && rays.hasRoom() && most - sent >= perProbe) {
        if (cursor == 0) {
            startPass();
        }

        const int probes = std::min({getTotal() - cursor, (most - sent) / perProbe, ProbeRays3D::kMostRunRays / perProbe});
        settings.pass = {settings.pass[0], start[0], start[1], start[2]};
        settings.run[0] = cursor;
        settings.run[1] = probes;
        settings.run[2] = static_cast<std::int32_t>(scene->getRoot());
        rays.add(settings, *scene, subject->sky ? subject->sky->cube : gpu::Device::Image{}, getState());
        addChanged(cursor, probes);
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

// The light that shows follows the first passes as their mean, then a change by the hysteresis of the grid, and at the end it averages the passes over a window that grows with them, so it comes to rest without a step.
void LiveProbes3D::startPass() noexcept {
    const float steady = 1.0F - subject->hysteresis;
    const bool spreads = spreading > 0;
    const float share = spreads ? std::max(steady, 2.0F / static_cast<float>(passes + 2)) : 1.0F / (1.0F / steady + static_cast<float>(averaged));
    settings.shares = {kFastShare, share, spreads ? 1.0F : 0.0F, 0.0F};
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
