#include "3d/graphics/LiveProbes3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <numbers>
#include <utility>

#include "3d/graphics/RadianceVolume3D.hpp"
#include "3d/graphics/RadianceVolumes3D.hpp"
#include "3d/graphics/TraceScene3D.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics3d {

LiveProbes3D::LiveProbes3D(graphics::Device& graphics, const std::array<int, 3>& gridCounts, int levelCount) : device(graphics), counts(gridCounts), levels(static_cast<std::size_t>(levelCount)) {
    state = createState();
}

graphics::Buffer LiveProbes3D::createState() const {
    return device.createBuffer(static_cast<std::size_t>(getTotal()) * levels.size() * ProbeRays3D::kProbeBytes, {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-live-probes3d", .announcesLoss = false});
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

// A place moves by less than a millimeter when the origin of its world does, so only a longer way counts as a move.
void LiveProbes3D::place(const lighting3d::LightProbeGrid3D& grid, std::span<const math::DVec3> middles) noexcept {
    constexpr double kLeastMove = 1e-3;
    stance = {.rotation = levels.size() > 1 ? math::Quat::identity() : grid.rotation, .size = grid.size};
    for (std::size_t level = 0; level < levels.size(); ++level) {
        if (math::DVec3::distance(levels[level].place, middles[level]) > kLeastMove) {
            levels[level].place = middles[level];
            moved = true;
        }
    }
}

// The rays of the first level stay with the triangles, since its probes stand closest to the surfaces that the camera sees.
std::uint64_t LiveProbes3D::findVolumes(const lighting3d::LightProbeGrid3D& grid, const RenderWorld3D& world, const RadianceVolumes3D& volumes, const ProbeRays3D& rays) noexcept {
    core::Fnv1a<std::uint64_t> key;
    for (std::size_t level = 1; level < levels.size(); ++level) {
        const Box box = getBox(stance, levels[level].place, level);
        const RadianceVolume3D* volume = grid.captureLayers == ~std::uint32_t{0} ? volumes.findAround(world, box.middle, box.size) : nullptr;
        levels[level].volume = volume != nullptr && rays.canMarch() ? volume : nullptr;
        key.mix(levels[level].volume != nullptr ? volume->getBlocks().getRevision() + 1 : 0);
    }

    return key.getValue();
}

void LiveProbes3D::follow(const lighting3d::LightProbeGrid3D& grid, std::uint64_t refreshes, const World& world, const RadianceVolumes3D& volumes, const ProbeRays3D& rays) {
    scene = world.scene;
    surroundings = world.surroundings;
    const TraceScene3D::Lights& lights = scene->getLights(world.lightList);
    settings.lights = {static_cast<std::int32_t>(lights.first), static_cast<std::int32_t>(lights.count), 0, static_cast<std::int32_t>(lights.surrounding)};
    const Subject found{
        .rotation = stance.rotation,
        .size = stance.size,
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
        .volumes = findVolumes(grid, *world.address, volumes, rays),
    };

    if (subject == found && !moved) {
        return;
    }

    // The sequence of the turns goes on while the world keeps changing, since every pass that began it again would look the same way.
    if (isResting()) {
        sequence = 0;
    }

    moved = false;
    subject = found;
    spreading = std::clamp(static_cast<int>(std::ceil(6.0F / (1.0F - grid.hysteresis))), kLeastSpreading, kMostSpreading);
    averaged = 0;

    // The blend distance has the least length that the surfaces read it with.
    constexpr float kLeastBlend = 1e-3F;
    const math::Color clear = grid.clearColor.getLinear();
    settings.right = pack(stance.rotation.rotate({1.0F, 0.0F, 0.0F}), grid.normalBias);
    settings.up = pack(stance.rotation.rotate({0.0F, 1.0F, 0.0F}), 1.0F / std::max(grid.blendDistance, kLeastBlend));
    settings.back = pack(stance.rotation.rotate({0.0F, 0.0F, 1.0F}), passes > 0 ? 1.0F : 0.0F);
    settings.size = pack(stance.size * 0.5F, 0.0F);
    settings.counts = {counts[0], counts[1], counts[2], grid.raysPerProbe};
    settings.clear = {clear.r, clear.g, clear.b, grid.farPlane};
    settings.irradiance = world.irradiance;
    settings.run[3] = std::bit_cast<std::int32_t>(grid.captureLayers);
    settings.sky = {};
    if (world.sky) {
        settings.skyTurn = world.sky->turn;
        settings.sky = {world.sky->light, 0.0F, world.sky->level, 1.0F};
    }
}

LiveProbes3D::Box LiveProbes3D::getBox(const Stance& stands, const math::DVec3& middle, std::size_t level) const noexcept {
    return {.middle = middle, .rotation = stands.rotation, .size = stands.size * static_cast<float>(1U << level)};
}

bool LiveProbes3D::isFar(const Box& from, const Box& to) const noexcept {
    const math::Vec3 cell = getCell(from.size);
    const float angle = math::Quat::angleBetween(from.rotation, to.rotation);
    const auto way = static_cast<float>(math::DVec3::distance(from.middle, to.middle));
    const float farthest = way + angle * from.size.getLength() * 0.5F + (to.size - from.size).getLength() * 0.5F;
    return angle > kMostTurn || farthest > std::min({cell.x, cell.y, cell.z}) * 0.5F;
}

ProbeRays3D::Move LiveProbes3D::makeMove(const Box& from, std::size_t source, const Box& to, std::size_t level) const {
    const std::array<int, 3>& start = levels[level].start;
    const std::array<int, 3>& oldStart = levels[source].start;
    return {
        .right = pack(to.rotation.rotate({1.0F, 0.0F, 0.0F}), 0.0F),
        .up = pack(to.rotation.rotate({0.0F, 1.0F, 0.0F}), 0.0F),
        .back = pack(to.rotation.rotate({0.0F, 0.0F, 1.0F}), 0.0F),
        .size = pack(to.size * 0.5F, 0.0F),
        .counts = {counts[0], counts[1], counts[2], 0},
        .start = {start[0], start[1], start[2], getFirst(static_cast<int>(level))},
        .oldRight = pack(from.rotation.rotate({1.0F, 0.0F, 0.0F}), 0.0F),
        .oldUp = pack(from.rotation.rotate({0.0F, 1.0F, 0.0F}), 0.0F),
        .oldBack = pack(from.rotation.rotate({0.0F, 0.0F, 1.0F}), 0.0F),
        .oldSize = pack(from.size * 0.5F, 0.0F),
        .oldCounts = {counts[0], counts[1], counts[2], 0},
        .oldStart = {oldStart[0], oldStart[1], oldStart[2], getFirst(static_cast<int>(source))},
        .way = pack((to.middle - from.middle).toVec3(), kEdgeCells),
        .around = surroundings,
    };
}

// The widest level moves first, since the probes that enter a smaller one take the light of the next wider one.
void LiveProbes3D::moveLight(ProbeRays3D& rays) {
    if (!held || held->rotation != stance.rotation || held->size != stance.size) {
        const bool turns = !held || isFar(getBox(*held, levels.front().middle, 0), getBox(stance, levels.front().place, 0));
        waits = turns && !rays.hasRoom(levels.size());
        if (turns && !waits) {
            turn(rays);
        }

        return;
    }

    waits = false;
    for (std::size_t level = levels.size(); level > 0; --level) {
        shift(rays, level - 1);
    }
}

// A probe that enters the widest level takes the light of its edge, unless the level jumped farther than its size and leaves no light of the old place to start from.
void LiveProbes3D::shift(ProbeRays3D& rays, std::size_t index) {
    Level& level = levels[index];
    const Box from = getBox(*held, level.middle, index);
    const math::Vec3 way = from.rotation.getInverse().rotate((level.place - level.middle).toVec3());
    const math::Vec3 cell = getCell(from.size);
    const std::array<float, 3> ways{way.x / cell.x, way.y / cell.y, way.z / cell.z};
    std::array<int, 3> cells{};
    bool jumps = false;
    for (std::size_t axis = 0; axis < ways.size(); ++axis) {
        const auto count = static_cast<float>(counts[axis]);
        cells[axis] = std::abs(ways[axis]) >= kLeastShift ? static_cast<int>(std::round(std::clamp(ways[axis], -count, count))) : 0;
        jumps = jumps || std::abs(cells[axis]) >= counts[axis];
    }

    if (cells == std::array<int, 3>{} || !rays.hasRoom()) {
        return;
    }

    const math::Vec3 whole{static_cast<float>(cells[0]) * cell.x, static_cast<float>(cells[1]) * cell.y, static_cast<float>(cells[2]) * cell.z};
    level.middle = jumps ? level.place : level.middle + math::DVec3::fromVec3(from.rotation.rotate(whole));

    const Box to = getBox(*held, level.middle, index);
    const bool widest = index + 1 == levels.size();
    ProbeRays3D::Move move = widest ? makeMove(from, index, to, index) : makeMove(getBox(*held, levels[index + 1].middle, index + 1), index + 1, to, index);
    move.oldCounts[3] = 1;
    move.cells = {cells[0], cells[1], cells[2], 1};
    move.way[3] = widest && jumps ? -std::numeric_limits<float>::max() : kEdgeCells;
    for (std::size_t axis = 0; axis < cells.size(); ++axis) {
        level.start[axis] = (level.start[axis] + cells[axis] + counts[axis]) % counts[axis];
        move.start[axis] = level.start[axis];
    }

    rays.add(move, {}, getState());
    level.changed = {.first = 0, .end = getTotal()};
}

// Each level takes the light of the smallest level before that is as large, or of the widest one. The first light of a grid takes nothing from a state that holds none.
void LiveProbes3D::turn(ProbeRays3D& rays) {
    if (held) {
        std::swap(state, before);
        if (!state.isValid()) {
            state = createState();
        }
    }

    const Stance old = held.value_or(stance);
    const float growth = std::max({stance.size.x / old.size.x, stance.size.y / old.size.y, stance.size.z / old.size.z});
    for (std::size_t level = 0; level < levels.size(); ++level) {
        std::size_t source = level;
        while (source + 1 < levels.size() && static_cast<float>(1U << (source - level)) < growth) {
            ++source;
        }

        ProbeRays3D::Move move = makeMove(getBox(old, levels[source].middle, source), source, getBox(stance, levels[level].place, level), level);
        move.way[3] = held ? kEdgeCells : -std::numeric_limits<float>::max();
        move.start = {0, 0, 0, getFirst(static_cast<int>(level))};
        rays.add(move, held ? before.getGpuBuffer() : gpu::Device::Buffer{}, getState());
    }

    for (Level& level : levels) {
        level.middle = level.place;
        level.start = {};
    }

    held = stance;
    touch();
}

void LiveProbes3D::addChanged(Level& level, int first, int count) const noexcept {
    Changed added{.first = first, .end = first + count};
    if (level.start != std::array<int, 3>{}) {
        const int layer = counts[0] * counts[2];
        const int lowest = (first / layer - level.start[1] + counts[1]) % counts[1];
        const int heights = (first + count - 1) / layer - first / layer + 1;
        const bool around = lowest + heights > counts[1];
        added = around ? Changed{.first = 0, .end = getTotal()} : Changed{.first = lowest * layer, .end = (lowest + heights) * layer};
    }

    const Changed& changed = level.changed;
    level.changed = changed.isEmpty() ? added : Changed{.first = std::min(changed.first, added.first), .end = std::max(changed.end, added.end)};
}

int LiveProbes3D::plan(ProbeRays3D& rays, int most, bool repeats) {
    if (!held || waits) {
        return 0;
    }

    if (isResting()) {
        before = {};
    }

    for (std::size_t level = 0; level < levels.size(); ++level) {
        const std::array<int, 3>& start = levels[level].start;
        settings.levels[level] = pack((levels[level].place - scene->getOrigin()).toVec3(), static_cast<float>((start[1] * counts[2] + start[2]) * counts[0] + start[0]));
    }

    const int total = getTotal() * getLevelCount();

    const int perProbe = subject->raysPerProbe;
    int sent = 0;
    while (!isResting() && rays.hasRoom() && most - sent >= perProbe) {
        if (cursor == 0) {
            startPass();
        }

        const int index = cursor / getTotal();
        const int first = cursor % getTotal();
        const int probes = std::min({getTotal() - first, (most - sent) / perProbe, ProbeRays3D::kMostRunRays / perProbe});
        settings.pass = {settings.pass[0], index, getLevelCount(), 0};
        settings.run[0] = first;
        settings.run[1] = probes;
        settings.run[2] = static_cast<std::int32_t>(scene->getRoot());
        rays.add(settings, *scene, levels[static_cast<std::size_t>(index)].volume, subject->sky ? subject->sky->cube : gpu::Device::Image{}, getState());
        addChanged(levels[static_cast<std::size_t>(index)], first, probes);
        cursor += probes;
        sent += probes * perProbe;
        if (cursor < total) {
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
    for (Level& level : levels) {
        level.changed = {.first = 0, .end = getTotal()};
    }
}

bool LiveProbes3D::hasChanged() const noexcept {
    return std::ranges::any_of(levels, [](const Level& level) { return !level.changed.isEmpty(); });
}

LiveProbes3D::Changed LiveProbes3D::takeChanged(int level) noexcept {
    return std::exchange(levels[static_cast<std::size_t>(level)].changed, {});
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
