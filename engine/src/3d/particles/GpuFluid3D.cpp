#include "3d/particles/GpuFluid3D.hpp"

#include <algorithm>
#include <bit>
#include <type_traits>
#include <utility>

#include "3d/particles/GpuSimulation3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuAlgorithms.hpp"

namespace haylen::particles3d {

GpuFluid3D::GpuFluid3D(GpuSimulation3D& simulation, bool onGrid, std::size_t capacity, const spatial3d::Cell3D& cells) : gpu(simulation), programs(simulation.getFluidPrograms()), grid(onGrid) {
    const spatial3d::Cell3D counts = FluidSolver3D::countSamples(cells);
    sampleCount = static_cast<std::size_t>(counts.x) * static_cast<std::size_t>(counts.y) * static_cast<std::size_t>(counts.z);
    splats = make(sampleCount * kEntryWords, "haylen-fluid3d-splats");
    levels = make(sampleCount, "haylen-fluid3d-levels");
    if (grid) {
        nodeCount = static_cast<std::size_t>(cells.x + 2) * static_cast<std::size_t>(cells.y + 2) * static_cast<std::size_t>(cells.z + 2);
        nodes = make(nodeCount * kEntryWords, "haylen-fluid3d-nodes");
        particles = make(capacity * kGridFloats, "haylen-fluid3d-particles");
        return;
    }

    const std::size_t cellCount = static_cast<std::size_t>(cells.x) * static_cast<std::size_t>(cells.y) * static_cast<std::size_t>(cells.z);
    particles = make(capacity * kFloats, "haylen-fluid3d-particles");
    moved = make(capacity * kFloats, "haylen-fluid3d-particles");
    keys = make(capacity, "haylen-fluid3d-keys");
    order = make(capacity, "haylen-fluid3d-order");
    starts = make(cellCount + 1, "haylen-fluid3d-starts");
    pressures = make(capacity, "haylen-fluid3d-pressures");
}

graphics::Buffer GpuFluid3D::make(std::size_t words, std::string_view label) {
    return programs.getDevice().createBuffer(words * sizeof(std::uint32_t), {.usage = {.storage = true}, .update = graphics::Buffer::Update::Dynamic, .label = label, .announcesLoss = false});
}

bool GpuFluid3D::isReady() {
    return gpu.isFluidReady();
}

void GpuFluid3D::add(std::span<const FluidSolver3D::Particle> news) {
    added.insert(added.end(), news.begin(), news.end());
}

void GpuFluid3D::clear() noexcept {
    count = 0;
    added.clear();
}

GpuFluid3D::Step GpuFluid3D::describe(const FluidSettings3D& settings) const {
    const math::Vec3 corner = settings.origin - settings.solid.position;
    Step step{
        .cells = {settings.cells.x, settings.cells.y, settings.cells.z, static_cast<std::int32_t>(count)},
        .size = {settings.size.x, settings.size.y, settings.size.z, settings.seconds},
        .origin = {corner.x, corner.y, corner.z, settings.spacing},
        .gravity = {settings.gravity.x, settings.gravity.y, settings.gravity.z, settings.maxSpeed},
        .shares = {settings.viscosity, settings.friction, settings.restitution, 0.0F},
        .counts = {static_cast<std::int32_t>(settings.obstacles.size()), grid ? kGridFloats : kFloats, 0, 0},
    };
    for (std::size_t index = 0; index < settings.obstacles.size(); ++index) {
        const Fluid3D::Obstacle& obstacle = settings.obstacles[index];
        step.obstacles[index] = {obstacle.position.x, obstacle.position.y, obstacle.position.z, obstacle.radius};
        step.obstacleSpeeds[index] = {obstacle.velocity.x, obstacle.velocity.y, obstacle.velocity.z, 0.0F};
    }

    return step;
}

graphics::ComputePrograms::Named GpuFluid3D::writeStep(const Step& step) {
    return {.name = "fluid3d_step", .resource = programs.writeUniforms(std::as_bytes(std::span(&step, 1)))};
}

graphics::ComputePrograms::Named GpuFluid3D::getParticles() const {
    return {.name = "fluid3d_particles", .resource = {.buffer = particles}};
}

graphics::ComputePrograms::Named GpuFluid3D::getMoved() const {
    return {.name = "fluid3d_moved", .resource = {.buffer = moved}};
}

void GpuFluid3D::dispatch(Program program, std::initializer_list<graphics::ComputePrograms::Named> named, std::size_t invocations) {
    programs.dispatch(programs.get(static_cast<std::size_t>(program)), named, static_cast<int>((invocations + kGroup - 1) / kGroup));
}

void GpuFluid3D::takeAdded(const FluidSettings3D& settings) {
    if (added.empty()) {
        return;
    }

    static_assert(sizeof(FluidSolver3D::Particle) == kFloats * sizeof(std::uint32_t) && std::is_trivially_copyable_v<FluidSolver3D::Particle>);
    std::vector<std::uint32_t> words(added.size() * kFloats);
    std::ranges::copy(std::as_bytes(std::span(added)), std::as_writable_bytes(std::span(words)).begin());
    programs.writeWords(addedWords, words, "haylen-fluid3d-added");

    const std::size_t before = count;
    count += added.size();
    Step step = describe(settings);
    step.counts[2] = static_cast<std::int32_t>(before);
    dispatch(Program::Add, {writeStep(step), getParticles(), {.name = "fluid3d_added", .resource = programs.readWords(addedWords)}}, added.size());
    added.clear();
}

void GpuFluid3D::step(const FluidSettings3D& settings) {
    takeAdded(settings);
    if (count == 0) {
        return;
    }

    if (grid) {
        stepGrid(settings);
    } else {
        stepParticles(settings);
    }
}

void GpuFluid3D::stepParticles(const FluidSettings3D& settings) {
    const graphics::ComputePrograms::Named step = writeStep(describe(settings));
    const graphics::ComputePrograms::Named solid{.name = "fluid3d_solid", .resource = gpu.getSolid(settings.solid.field)};
    const graphics::ComputePrograms::Named ordered{.name = "fluid3d_order", .resource = {.buffer = order}};
    const graphics::ComputePrograms::Named cellStarts{.name = "fluid3d_starts", .resource = {.buffer = starts}};
    const graphics::ComputePrograms::Named pressed{.name = "fluid3d_pressures", .resource = {.buffer = pressures}};
    dispatch(Program::Predict, {step, getParticles(), solid, ordered, {.name = "fluid3d_keys", .resource = {.buffer = keys}}}, count);

    const std::size_t cellCount = static_cast<std::size_t>(settings.cells.x) * static_cast<std::size_t>(settings.cells.y) * static_cast<std::size_t>(settings.cells.z);
    programs.getComposer().getAlgorithms().sort(keys, {.values = order, .count = count, .method = graphics::GpuAlgorithms::SortMethod::Counting, .keyCount = cellCount, .starts = starts});
    dispatch(Program::Gather, {step, getParticles(), getMoved(), ordered}, count);
    std::swap(particles, moved);

    for (int pass = 0; pass < settings.iterations; ++pass) {
        dispatch(Program::Density, {step, getParticles(), cellStarts, pressed}, count);
        dispatch(Program::Solve, {step, getParticles(), getMoved(), cellStarts, pressed, solid}, count);
        std::swap(particles, moved);
    }

    dispatch(Program::Smooth, {step, getParticles(), getMoved(), cellStarts}, count);
    std::swap(particles, moved);
}

void GpuFluid3D::stepGrid(const FluidSettings3D& settings) {
    const Step block = describe(FluidSolver3D::dividePart(settings));
    const graphics::ComputePrograms::Named step = writeStep(block);
    const graphics::ComputePrograms::Named clearing = writeClear(block, nodeCount);
    const graphics::ComputePrograms::Named solid{.name = "fluid3d_solid", .resource = gpu.getSolid(settings.solid.field)};
    const graphics::ComputePrograms::Named grids{.name = "fluid3d_nodes", .resource = {.buffer = nodes}};
    for (int part = 0; part < settings.iterations; ++part) {
        dispatch(Program::Clear, {clearing, {.name = "fluid3d_cleared", .resource = {.buffer = nodes}}}, nodeCount);
        dispatch(Program::Splat, {step, getParticles(), grids}, count);
        dispatch(Program::Press, {step, getParticles(), grids}, count);
        dispatch(Program::Slow, {step, grids, solid}, nodeCount);
        dispatch(Program::Advance, {step, getParticles(), grids, solid}, count);
    }
}

graphics::ComputePrograms::Named GpuFluid3D::writeClear(Step step, std::size_t entries) {
    step.counts[3] = static_cast<std::int32_t>(entries);
    return writeStep(step);
}

void GpuFluid3D::showSurface(const FluidSettings3D& settings, float lead, graphics3d::MarchingMesh3D& mesh) {
    takeAdded(settings);
    if (count == 0) {
        mesh.clear();
        return;
    }

    Step block = describe(settings);
    block.shares.w = lead;
    dispatch(Program::Clear, {writeClear(block, sampleCount), {.name = "fluid3d_cleared", .resource = {.buffer = splats}}}, sampleCount);

    const spatial3d::Cell3D samples = FluidSolver3D::countSamples(settings.cells);
    const graphics::ComputePrograms::Named step = writeStep(block);
    const graphics::ComputePrograms::Named sums{.name = "fluid3d_splats", .resource = {.buffer = splats}};
    const graphics::ComputePrograms::Named raw{.name = "fluid3d_levels", .resource = {.buffer = levels}};
    const auto divide = [](int value) { return (value + kSampleGroup - 1) / kSampleGroup; };
    const std::array<int, 3> groups{divide(samples.x), divide(samples.y), divide(samples.z)};
    dispatch(Program::Cover, {step, getParticles(), sums}, count);
    programs.dispatch(programs.get(static_cast<std::size_t>(Program::Level)), {step, sums, raw}, groups);
    programs.dispatch(programs.get(static_cast<std::size_t>(Program::Soften)), {step, sums, raw, mesh.getSamples()}, groups);

    mesh.prepare({.cells = {.first = {}, .end = {samples.x - 1, samples.y - 1, samples.z - 1}}});
    mesh.march(programs, static_cast<std::size_t>(Program::Count), static_cast<std::size_t>(Program::Surface), {});
}

} // namespace haylen::particles3d
