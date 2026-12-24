#include "haylen/3d/particles/Fluid3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "3d/particles/FluidSettings3D.hpp"
#include "3d/particles/FluidSolver3D.hpp"
#include "3d/particles/GpuFluid3D.hpp"
#include "3d/particles/GpuSimulation3D.hpp"
#include "3d/particles/ParticleKit3D.hpp"
#include "3d/particles/PlaceWriter3D.hpp"
#include "3d/procedural/MarchingSlabs3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/graphics/ComputePrograms.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/UnsupportedError.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::particles3d {

// The samples of the surface as the walk of marching cubes reads them, two in each cell from half a cell before the box.
class Fluid3D::Samples final {
  public:
    Samples(const Fluid3D& source, const spatial3d::Cell3D& size) : values(source.samples), counts(size), spacing(source.options.radius * kCellRadii * 0.5F), corner(source.options.box.min - math::Vec3{spacing, spacing, spacing}) {}

    [[nodiscard]] float getSample(int x, int y, int z) const noexcept {
        return values[(static_cast<std::size_t>(z) * static_cast<std::size_t>(counts.y) + static_cast<std::size_t>(y)) * static_cast<std::size_t>(counts.x) + static_cast<std::size_t>(x)];
    }
    [[nodiscard]] math::Vec3 getPlace(int x, int y, int z) const noexcept {
        return corner + math::Vec3{static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)} * spacing;
    }
    [[nodiscard]] math::Vec3 getGradient(int x, int y, int z) const noexcept {
        const spatial3d::Cell3D low{std::max(x - 1, 0), std::max(y - 1, 0), std::max(z - 1, 0)};
        const spatial3d::Cell3D high{std::min(x + 1, counts.x - 1), std::min(y + 1, counts.y - 1), std::min(z + 1, counts.z - 1)};
        return {(getSample(high.x, y, z) - getSample(low.x, y, z)) / static_cast<float>(high.x - low.x), (getSample(x, high.y, z) - getSample(x, low.y, z)) / static_cast<float>(high.y - low.y), (getSample(x, y, high.z) - getSample(x, y, low.z)) / static_cast<float>(high.z - low.z)};
    }

    // The slabs take their colors once they are built.
    [[nodiscard]] static bool hasColors() noexcept {
        return false;
    }
    [[nodiscard]] static math::Color getColor(int, int, int) noexcept {
        return math::Color::white();
    }

  private:
    std::span<const float> values;
    spatial3d::Cell3D counts;
    float spacing;
    math::Vec3 corner;
};

Fluid3D::Fluid3D(const Options& settings, core::JobSystem& workers, std::shared_ptr<ParticleKit3D> sharedKit) : options(settings), jobs(workers), kit(std::move(sharedKit)) {
    check(options);
    cells = findCells(options);
    makeSimulation();
}

Fluid3D::~Fluid3D() = default;

void Fluid3D::describe(core::TypeBuilder<Fluid3D>& type) {
    type.name("Fluid3D");
    type.property<&Fluid3D::getGravity, &Fluid3D::setGravity>("gravity").property<&Fluid3D::getViscosity, &Fluid3D::setViscosity>("viscosity").property<&Fluid3D::getCount>("count");
}

void Fluid3D::makeSimulation() {
    GpuSimulation3D& simulation = *kit->getGpuSimulation();
    graphics::Device& device = kit->getDevice();
    graphics3d::MarchingMesh3D::Options surface = describeSurface();
    if (options.simulation == EmitterConfig3D::Simulation::Gpu) {
        simulation.noteCpuSimulation();
        surface.compute = !simulation.getRefusal() && graphics3d::MarchingMesh3D::runs(device.getGpu().getCapabilities(), surface);
    }

    mesh = std::make_unique<graphics3d::MarchingMesh3D>(device, simulation.getPrograms().getComposer(), surface);
    if (!surface.compute) {
        solver = std::make_unique<FluidSolver3D>();
        return;
    }

    gpu = std::make_unique<GpuFluid3D>(simulation, options.method == Method::Mpm, options.maxParticles, cells);

    // The particles lived on the lost device alone, so the fluid goes on without any, as after a clear.
    device.follow({.refill = [this] { clear(); }}, lifetime.getLifetime());
}

void Fluid3D::check(const Options& settings) {
    if (!settings.box.min.isFinite() || !settings.box.max.isFinite()) {
        throw std::invalid_argument("The box of a fluid needs finite numbers.");
    }

    if (!(settings.radius > 0.0F) || !std::isfinite(settings.radius)) {
        throw std::invalid_argument("The radius of the particles of a fluid is above 0.");
    }

    const math::Vec3 size = settings.box.max - settings.box.min;
    const float cell = settings.radius * kCellRadii;
    if (std::min({size.x, size.y, size.z}) < cell) {
        throw std::invalid_argument("Each side of the box of a fluid is at least four times as long as the radius of its particles.");
    }

    // The largest side is compared before the cells are counted, so a huge box overflows no count.
    const spatial3d::Cell3D counted = std::max({size.x, size.y, size.z}) / cell <= static_cast<float>(kMaxCells) ? findCells(settings) : spatial3d::Cell3D{static_cast<int>(kMaxCells), 2, 1};
    if (static_cast<std::size_t>(counted.x) * static_cast<std::size_t>(counted.y) * static_cast<std::size_t>(counted.z) > kMaxCells) {
        throw std::invalid_argument(std::format("The box of a fluid holds at most {} cells, whose sides are four times as long as the radius of its particles. Give the particles a larger \"radius\" or the fluid a smaller \"box\".", kMaxCells));
    }

    if (settings.iterations < 1 || settings.iterations > kMaxIterations) {
        throw std::invalid_argument(std::format("A fluid takes from 1 to {} iterations.", kMaxIterations));
    }

    if (settings.maxParticles < 1 || settings.maxParticles > kMaxParticles) {
        throw std::invalid_argument(std::format("A fluid holds from 1 to {} particles.", kMaxParticles));
    }

    if (!(settings.maxSpeed > 0.0F) || !std::isfinite(settings.maxSpeed)) {
        throw std::invalid_argument("The \"maxSpeed\" of a fluid is above 0.");
    }

    checkShare(settings.viscosity, "viscosity");
    checkShare(settings.friction, "friction");
    checkShare(settings.restitution, "restitution");
    checkFinite(settings.gravity, "gravity");
}

void Fluid3D::checkShare(float value, std::string_view name) {
    if (!(value >= 0.0F && value <= 1.0F)) {
        throw std::invalid_argument(std::format("The {} of a fluid goes from 0 to 1.", name));
    }
}

void Fluid3D::checkFinite(math::Vec3 value, std::string_view name) {
    if (!value.isFinite()) {
        throw std::invalid_argument(std::format("The {} of a fluid needs finite numbers.", name));
    }
}

spatial3d::Cell3D Fluid3D::findCells(const Options& settings) noexcept {
    const math::Vec3 size = (settings.box.max - settings.box.min) / (settings.radius * kCellRadii);
    const auto count = [](float side) { return std::max(static_cast<int>(std::ceil(side - kCellSlack)), 1); };
    return {count(size.x), count(size.y), count(size.z)};
}

// The cells of the surface are half as long as those of the grid and start half a cell before the box, so the surface closes at its walls.
graphics3d::MarchingMesh3D::Options Fluid3D::describeSurface() const {
    const spatial3d::Cell3D counts = FluidSolver3D::countSamples(cells);
    const float spacing = options.radius * kCellRadii * 0.5F;
    return {.name = "fluid", .cells = {counts.x - 1, counts.y - 1, counts.z - 1}, .origin = options.box.min - math::Vec3{spacing, spacing, spacing}, .spacing = spacing, .bounds = options.box, .maxTriangles = options.maxTriangles, .compute = false};
}

EmitterConfig3D::Simulation Fluid3D::getSimulation() const noexcept {
    return gpu ? EmitterConfig3D::Simulation::Gpu : EmitterConfig3D::Simulation::Cpu;
}

std::size_t Fluid3D::readPositions(std::span<float> values) const {
    if (gpu) {
        throw graphics::UnsupportedError("A fluid that moves on the GPU keeps its particles there, so the CPU reads none of them. Make the fluid with the simulation \"cpu\" to read its particles.");
    }

    const std::span<const FluidSolver3D::Particle> particles = solver->getParticles();
    const FluidSettings3D step = describeStep();
    return PlaceWriter3D::write(values, particles.size(), [&](std::size_t index) { return step.origin + FluidSolver3D::getLedPlace(step, particles[index], pending) * step.spacing; });
}

bool Fluid3D::spawn(math::Vec3 position, math::Vec3 velocity) {
    checkFinite(position, "position of a particle");
    checkFinite(velocity, "velocity of a particle");
    if (count == options.maxParticles) {
        return false;
    }

    const float spacing = options.radius * kCellRadii;
    const math::Vec3 inside = math::Vec3::max(math::Vec3::min(position, options.box.max), options.box.min) - options.box.min;
    const FluidSolver3D::Particle particle{.place = inside / spacing, .speed = velocity / spacing};
    if (gpu) {
        gpu->add(std::span(&particle, 1));
    } else {
        solver->add(std::span(&particle, 1));
    }

    ++count;
    return true;
}

std::size_t Fluid3D::fill(const math::Box3D& area, math::Vec3 velocity) {
    checkFinite(area.min, "area to fill");
    checkFinite(area.max, "area to fill");
    const math::Vec3 margin{options.radius, options.radius, options.radius};
    const math::Vec3 low = math::Vec3::max(area.min, options.box.min) + margin;
    const math::Vec3 room = math::Vec3::min(area.max, options.box.max) - margin - low;
    const float distance = options.radius * 2.0F;

    // A rounding never leaves out the last particle of a side.
    const auto along = [distance](float side) { return side < -kCellSlack * distance ? 0 : static_cast<int>(side / distance + kCellSlack) + 1; };
    const spatial3d::Cell3D counts{along(room.x), along(room.y), along(room.z)};
    const std::size_t before = count;
    for (int y = 0; y < counts.y; ++y) {
        for (int z = 0; z < counts.z; ++z) {
            for (int x = 0; x < counts.x; ++x) {
                if (!spawn(low + math::Vec3{static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)} * distance, velocity)) {
                    return count - before;
                }
            }
        }
    }

    return count - before;
}

void Fluid3D::clear() {
    count = 0;
    pending = 0.0F;
    mesh->clear();
    if (gpu) {
        gpu->clear();
    } else {
        solver->clear();
    }
}

void Fluid3D::setObstacles(std::span<const Obstacle> value) {
    if (value.size() > kMaxObstacles) {
        throw std::invalid_argument(std::format("A fluid flows around at most {} obstacles.", kMaxObstacles));
    }

    for (const Obstacle& obstacle : value) {
        checkFinite(obstacle.position, "position of an obstacle");
        checkFinite(obstacle.velocity, "velocity of an obstacle");
        if (!(obstacle.radius > 0.0F) || !std::isfinite(obstacle.radius)) {
            throw std::invalid_argument("The radius of an obstacle of a fluid is above 0.");
        }
    }

    const float spacing = options.radius * kCellRadii;
    placed.clear();
    for (const Obstacle& obstacle : value) {
        placed.push_back({.position = (obstacle.position - options.box.min) / spacing, .radius = obstacle.radius / spacing, .velocity = obstacle.velocity / spacing});
    }
}

void Fluid3D::setCollisionField(const PlacedDistanceField3D& field) {
    checkFinite(field.position, "position of the solid");
    solid = field;
}

void Fluid3D::setGravity(math::Vec3 value) {
    checkFinite(value, "gravity");
    options.gravity = value;
}

void Fluid3D::setViscosity(float value) {
    checkShare(value, "viscosity");
    options.viscosity = value;
}

// The friction and the viscosity count for a step, so each touch or part of a step takes the share that adds up to them.
FluidSettings3D Fluid3D::describeStep() const {
    const float spacing = options.radius * kCellRadii;
    const bool onGrid = options.method == Method::Mpm;
    const auto parts = static_cast<float>(options.iterations);
    const auto divide = [](float share, float times) { return 1.0F - math::Math::pow(1.0F - share, 1.0F / times); };
    return {
        .cells = cells,
        .size = (options.box.max - options.box.min) / spacing,
        .origin = options.box.min,
        .spacing = spacing,
        .solid = solid,
        .obstacles = placed,
        .gravity = options.gravity / spacing,
        .seconds = kStep,
        .viscosity = onGrid ? divide(options.viscosity, parts) : options.viscosity,
        .friction = divide(options.friction, onGrid ? parts : parts + 1.0F),
        .restitution = options.restitution,
        .maxSpeed = options.maxSpeed / spacing,
        .iterations = options.iterations,
    };
}

void Fluid3D::update(float deltaSeconds) {
    if (!(deltaSeconds >= 0.0F) || !std::isfinite(deltaSeconds)) {
        throw std::invalid_argument("The time of the update of a fluid is at least 0.");
    }

    if (!kit->isRunning() || (gpu && !gpu->isReady())) {
        return;
    }

    if (count == 0) {
        mesh->clear();
        return;
    }

    const FluidSettings3D step = describeStep();
    pending = std::min(pending + deltaSeconds, kStep * static_cast<float>(kMaxSteps));
    for (; pending >= kStep; pending -= kStep) {
        if (gpu) {
            gpu->step(step);
        } else if (options.method == Method::Mpm) {
            solver->stepGrid(step, jobs);
        } else {
            solver->stepParticles(step, jobs);
        }
    }

    showSurface(step, pending);
}

void Fluid3D::showSurface(const FluidSettings3D& step, float lead) {
    if (gpu) {
        gpu->showSurface(step, lead, *mesh);
        return;
    }

    const spatial3d::Cell3D counts = FluidSolver3D::countSamples(cells);
    const graphics3d::MarchingMesh3D::Cells walked{.first = {}, .end = {counts.x - 1, counts.y - 1, counts.z - 1}};
    solver->sampleSurface(step, lead, jobs, samples);
    procedural3d::MarchingSlabs3D::build(Samples(*this, counts), walked, jobs, slabs, geometry, [](procedural3d::Geometry3D& slab) { slab.colors.assign(slab.positions.size(), math::Color::white()); });
    mesh->show(geometry, walked);
}

} // namespace haylen::particles3d
