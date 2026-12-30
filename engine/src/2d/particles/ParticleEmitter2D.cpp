#include "haylen/2d/particles/ParticleEmitter2D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <format>
#include <limits>
#include <optional>
#include <stdexcept>
#include <tuple>
#include <utility>

#include "2d/particles/GpuEmitter2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/SpriteInstance2D.hpp"
#include "haylen/2d/lighting/Light2D.hpp"
#include "haylen/2d/lighting/LightFlicker2D.hpp"
#include "haylen/2d/particles/ImageShape2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Math.hpp"
#include "particles/EmitterKeys.hpp"
#include "particles/ModuleOptions.hpp"

namespace haylen::particles2d {

const ParticleEmitter2D::CollisionWorldOptions ParticleEmitter2D::kDefaultCollisionWorld{};

debug::ObjectCounter& ParticleEmitter2D::emitterCounter = *new debug::ObjectCounter("ParticleEmitter", debug::ObjectCounter::Kind::Native);
debug::ObjectCounter& ParticleEmitter2D::particleCounter = *new debug::ObjectCounter("Particle", debug::ObjectCounter::Kind::Native);

void ParticleEmitter2D::validate(const EmitterConfig2D& settings) {
    if (!settings.texture.isValid() || settings.maxParticles == 0 || settings.colors.empty()) {
        throw std::invalid_argument("A particle emitter needs a texture, room for particles and at least one color.");
    }

    if (settings.maxParticles > kMaxParticles) {
        throw std::invalid_argument("A particle emitter holds at most 1000000 particles.");
    }

    if (!(settings.rate >= 0.0F && std::isfinite(settings.rate)) || !(settings.lifetime.min > 0.0F && settings.lifetime.max >= settings.lifetime.min)) {
        throw std::invalid_argument("Particles need a finite, non-negative rate and a positive lifetime range.");
    }

    if (!(settings.duration >= 0.0F && std::isfinite(settings.duration)) || !(settings.prewarm >= 0.0F && settings.prewarm <= kMaxPrewarm)) {
        throw std::invalid_argument("Particle durations must be finite and not negative, and prewarm times must be from 0 to 60 seconds.");
    }

    if (settings.cycle != EmitterConfig2D::Cycle::Endless && settings.duration < kMinimumCycle) {
        throw std::invalid_argument("A particle emitter that plays once or loops needs a duration of at least 0.001 seconds.");
    }

    if (!(settings.delay >= 0.0F && std::isfinite(settings.delay)) || !(settings.rateOverDistance >= 0.0F && std::isfinite(settings.rateOverDistance))) {
        throw std::invalid_argument("A particle delay and a rate over distance must be finite and not negative.");
    }

    validateBursts(settings);
    validateMotion(settings);
    validateLook(settings);
    validateShape(settings);
    validateModules(settings);
}

void ParticleEmitter2D::validateModules(const EmitterConfig2D& settings) {
    for (const EmitterConfig2D::Module& module : settings.modules) {
        if (!module.client.isPresent()) {
            throw std::invalid_argument(std::format("A particle emitter names the module \"{}\", which no plugin added.", module.name));
        }

        if (module.lifetime.isEnded()) {
            throw std::invalid_argument(std::format("A particle emitter names the module \"{}\", which left its registry.", module.name));
        }

        static_cast<void>(haylen::particles::ModuleOptions::resolve(module));
    }
}

void ParticleEmitter2D::validateBursts(const EmitterConfig2D& settings) {
    std::int64_t fired = 0;
    for (const EmitterConfig2D::Burst& planned : settings.bursts) {
        if (planned.cycles < 1 || !(planned.interval >= 0.0F && std::isfinite(planned.interval)) || planned.count.min > planned.count.max || !(planned.probability >= 0.0F && planned.probability <= 1.0F)) {
            throw std::invalid_argument("A particle burst needs at least one cycle, an interval of at least 0, a count range whose minimum is at most its maximum and a probability from 0 to 1.");
        }

        const float last = planned.time + planned.interval * static_cast<float>(planned.cycles - 1);
        if (!(planned.time >= 0.0F && std::isfinite(last)) || (settings.cycle != EmitterConfig2D::Cycle::Endless && last > settings.duration)) {
            throw std::invalid_argument("Particle bursts need a time inside the emission cycle.");
        }

        fired += planned.cycles;
    }

    if (fired > kMaxFirings) {
        throw std::invalid_argument(std::format("The bursts of a particle emitter fire at most {} times together.", kMaxFirings));
    }
}

void ParticleEmitter2D::validateMotion(const EmitterConfig2D& settings) {
    const EmitterConfig2D::Turbulence& turbulence = settings.turbulence;
    if (!std::isfinite(turbulence.strength) || !(turbulence.frequency > 0.0F && std::isfinite(turbulence.frequency)) || !std::isfinite(turbulence.speed)) {
        throw std::invalid_argument("Particle turbulence needs a finite strength and speed and a positive frequency.");
    }

    for (const EmitterConfig2D::Attractor& attractor : settings.attractors) {
        if (!std::isfinite(attractor.strength) || !(attractor.radius >= 0.0F && std::isfinite(attractor.radius)) || !(attractor.killRadius >= 0.0F && std::isfinite(attractor.killRadius))) {
            throw std::invalid_argument("A particle attractor needs a finite strength and a radius and a kill radius of at least 0.");
        }
    }

    const EmitterConfig2D::Collision& collision = settings.collision;
    if (!(collision.bounce >= 0.0F && std::isfinite(collision.bounce)) || !(collision.friction >= 0.0F && collision.friction <= 1.0F) || !(collision.lifeLoss >= 0.0F && collision.lifeLoss <= 1.0F)) {
        throw std::invalid_argument("Particle collision needs a bounce of at least 0, and a friction and a life loss from 0 to 1.");
    }

    if (!(collision.sizeScale >= 0.0F && std::isfinite(collision.sizeScale))) {
        throw std::invalid_argument("Particle collision needs a finite size scale of at least 0.");
    }

    if (collision.type == EmitterConfig2D::Collision::Type::Bounds && !(collision.area.width > 0.0F && collision.area.height > 0.0F)) {
        throw std::invalid_argument("Particle collision with bounds needs an area with a positive width and height.");
    }

    if (settings.bounds && !(settings.bounds->width > 0.0F && settings.bounds->height > 0.0F)) {
        throw std::invalid_argument("Particle bounds need a positive width and height.");
    }

    for (const EmitterConfig2D::SubEmitter& sub : settings.subEmitters) {
        if (!sub.config || sub.count.min > sub.count.max || !(sub.rate >= 0.0F && std::isfinite(sub.rate)) || !(sub.probability >= 0.0F && sub.probability <= 1.0F) || !std::isfinite(sub.inheritVelocity)) {
            throw std::invalid_argument("A particle sub-emitter needs an effect, a count range whose minimum is at most its maximum, a finite rate of at least 0 and a probability from 0 to 1.");
        }

        validate(*sub.config);
    }
}

void ParticleEmitter2D::validateLook(const EmitterConfig2D& settings) {
    if (!settings.frames.empty() && (settings.frameGrid.columns > 0 || settings.frameGrid.rows > 0)) {
        throw std::invalid_argument("A particle emitter takes either frames or a frame grid, not both.");
    }

    const EmitterConfig2D::FrameGrid& grid = settings.frameGrid;
    if ((grid.columns > 0 || grid.rows > 0) && (grid.columns < 1 || grid.rows < 1 || grid.count < 0 || std::int64_t{grid.columns} * grid.rows > kMaxFrames || grid.count > grid.columns * grid.rows)) {
        throw std::invalid_argument("A particle frame grid needs at least one column and one row, at most 65536 cells and a count of at most its cells.");
    }

    if (!(settings.frameRate > 0.0F && std::isfinite(settings.frameRate))) {
        throw std::invalid_argument("A particle frame rate must be positive and finite.");
    }

    Ribbon2D::checkTimes(settings.colorTimes, settings.colors.size());

    const bool scaleValid = !settings.endSizeScale || settings.endSizeScale->min >= 0.0F;
    if (!scaleValid || !(settings.aspect.min > 0.0F) || !(settings.stretch >= 0.0F) || !(settings.rotationStep >= 0.0F) || !(settings.pixelSnap >= 0.0F)) {
        throw std::invalid_argument("A particle end size scale, stretch, rotation step and pixel snap must be at least 0, and an aspect must be positive.");
    }

    if (!(settings.tilt >= 0.0F && settings.tilt <= kMaxTilt)) {
        throw std::invalid_argument("A particle tilt must be from 0 to 1.5708 radians.");
    }

    const EmitterConfig2D::ParticleTrail& trail = settings.trail;
    if (trail.length > kMaxTrailLength || trail.length * settings.maxParticles > kMaxTrailPoints || !(trail.lifetime > 0.0F && std::isfinite(trail.lifetime)) || !(trail.widthStart >= 0.0F && trail.widthEnd >= 0.0F) || trail.colors.empty()) {
        throw std::invalid_argument("A particle trail holds at most 64 points, a million points across all the particles of the emitter, and needs a positive lifetime, widths of at least 0 and at least one color.");
    }

    if (settings.light && (!(settings.light->radius > 0.0F) || !(settings.light->intensity >= 0.0F) || !(settings.light->flicker.speed >= 0.0F) || !(settings.light->flicker.amount >= 0.0F && settings.light->flicker.amount <= 1.0F))) {
        throw std::invalid_argument("A particle light needs a positive radius, an intensity and a flicker speed of at least 0 and a flicker amount from 0 to 1.");
    }

    if (settings.particleLights && (!(settings.particleLights->radius > 0.0F) || !(settings.particleLights->intensity >= 0.0F) || settings.particleLights->max > kMaxParticleLights)) {
        throw std::invalid_argument("Particle lights need a positive radius, an intensity of at least 0 and at most 1024 lights.");
    }
}

void ParticleEmitter2D::validateShape(const EmitterConfig2D& settings) {
    using Shape = EmitterConfig2D::Shape;
    // Ear clipping finds no triangle in an outline that crosses itself everywhere, which leaves nothing to spawn in.
    if (settings.shape == Shape::Polygon && (std::fabs(math::Geometry2D::signedArea(settings.shapePoints)) <= 0.0F || math::Geometry2D::triangulate(settings.shapePoints).empty())) {
        throw std::invalid_argument("The polygon shape of a particle emitter needs at least three points that enclose an area.");
    }

    if (settings.shape == Shape::Polyline && settings.shapePoints.size() < 2) {
        throw std::invalid_argument("The polyline shape of a particle emitter needs at least two points.");
    }

    if (settings.shape == Shape::Image && !settings.shapeImage) {
        throw std::invalid_argument("The image shape of a particle emitter needs a shape image.");
    }

    if (!(settings.shapeThickness >= 0.0F && std::isfinite(settings.shapeThickness))) {
        throw std::invalid_argument("The shape thickness of a particle emitter must be finite and not negative.");
    }
}

template <typename Visit> void ParticleEmitter2D::Particles::forEachArray(Visit&& visit) {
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
    visit(trailCounts);
}

ParticleEmitter2D::ParticleEmitter2D(EmitterConfig2D settings, std::uint64_t seedValue, std::shared_ptr<GpuSimulation2D> gpu) : config(std::move(settings)), seed(seedValue), simulation(std::move(gpu)), random(seedValue), noise(seedValue) {
    validate(config);
    requireSimulation(config);
    prepare();
    restart();
}

ParticleEmitter2D::ParticleEmitter2D(ParticleEmitter2D&&) noexcept = default;
ParticleEmitter2D& ParticleEmitter2D::operator=(ParticleEmitter2D&&) noexcept = default;
ParticleEmitter2D::~ParticleEmitter2D() = default;

void ParticleEmitter2D::requireSimulation(const EmitterConfig2D& settings) const {
    if (settings.simulation == EmitterConfig2D::Simulation::Gpu && simulation == nullptr) {
        throw std::invalid_argument("A particle emitter that asks for the simulation \"gpu\" needs the GPU simulation of the 2D particles plugin, which the emitters that the particles module makes take.");
    }
}

// A configuration that moves the emitter between the CPU and the GPU leaves the live particles behind.
void ParticleEmitter2D::setConfig(EmitterConfig2D value) {
    validate(value);
    requireSimulation(value);
    const std::vector<EmitterConfig2D::SubEmitter> previous = std::move(config.subEmitters);
    config = std::move(value);
    prepareSubEmitters(previous);
    prepare();

    // The firings up to the time of the cycle are over, while a cycle that has not run yet still has those of its first moment to come.
    const auto coming = time > 0.0 ? std::ranges::upper_bound(firings, time, {}, &Firing::time) : firings.begin();
    nextBurst = static_cast<std::size_t>(coming - firings.begin());
    ++changes;
}

// The arrays of optional features follow the configuration, so a feature that turns on gives the live particles its neutral value.
void ParticleEmitter2D::prepare() {
    frames = config.frames;
    const EmitterConfig2D::FrameGrid& grid = config.frameGrid;
    if (grid.columns > 0) {
        const math::Vec2 cell = config.texture.getSize() / math::Vec2{static_cast<float>(grid.columns), static_cast<float>(grid.rows)};
        const int count = grid.count > 0 ? grid.count : grid.columns * grid.rows;
        frames.clear();
        for (int index = 0; index < count; ++index) {
            frames.push_back({static_cast<float>(index % grid.columns) * cell.x, static_cast<float>(index / grid.columns) * cell.y, cell.x, cell.y});
        }
    }

    firings.clear();
    for (std::size_t index = 0; index < config.bursts.size(); ++index) {
        const EmitterConfig2D::Burst& planned = config.bursts[index];
        for (int cycle = 0; cycle < planned.cycles; ++cycle) {
            firings.push_back({.time = planned.time + planned.interval * static_cast<float>(cycle), .burst = index});
        }
    }

    // Two firings of one burst at one time are the same, so this sort keeps the order of the bursts without the buffer that a stable sort allocates.
    std::ranges::sort(firings, [](const Firing& lhs, const Firing& rhs) { return std::tie(lhs.time, lhs.burst) < std::tie(rhs.time, rhs.burst); });
    prepareShape();

    using Mode = EmitterConfig2D::FrameMode;
    usesTints = !config.tints.empty() || config.colorFromImage || inheritsColor || !config.modules.empty();
    usesAspects = config.aspect.min != 1.0F || config.aspect.max != 1.0F;
    flatten = std::max(std::cos(config.tilt), 0.0F);
    usesFrameStarts = config.frameMode == Mode::LoopRandomStart || config.frameMode == Mode::Random;
    usesHits = config.collision.type != EmitterConfig2D::Collision::Type::None;
    if (prepareGpu()) {
        return;
    }

    const std::size_t count = getCount();
    const std::size_t capacity = config.maxParticles;
    // clang-format off
    const auto follow = [count, capacity](auto& values, bool used, auto neutral) {
        if (!used) {
            values.clear();
            values.shrink_to_fit();
            return;
        }

        if (values.size() != count) {
            values.assign(count, neutral);
        }

        values.reserve(capacity);
    };
    // clang-format on
    follow(particles.positions, true, math::Vec2{});
    follow(particles.velocities, true, math::Vec2{});
    follow(particles.ages, true, 0.0F);
    follow(particles.lifetimes, true, 1.0F);
    follow(particles.startSizes, true, 0.0F);
    follow(particles.endSizes, true, 0.0F);
    follow(particles.rotations, true, 0.0F);
    follow(particles.spins, true, 0.0F);
    follow(particles.radial, true, 0.0F);
    follow(particles.tangential, true, 0.0F);
    follow(particles.flags, true, std::uint8_t{0});
    follow(particles.tints, usesTints, math::Color::white());
    follow(particles.aspects, usesAspects, 1.0F);
    follow(particles.frames, usesFrameStarts, std::uint32_t{0});
    follow(particles.trailCounts, config.trail.length > 0, std::uint16_t{0});

    if (particles.trails.size() != count * config.trail.length) {
        particles.trails.assign(count * config.trail.length, math::Vec2{});
        std::fill(particles.trailCounts.begin(), particles.trailCounts.end(), std::uint16_t{0});
    }

    particles.trails.reserve(capacity * config.trail.length);

    // Particles that stuck go on once nothing collides.
    if (!usesHits) {
        for (std::uint8_t& flags : particles.flags) {
            flags &= kMirrored;
        }
    }

    prepareModuleViews();
}

// The particles of the GPU replace the arrays of the CPU, which hold nothing while the emitter simulates on the GPU.
bool ParticleEmitter2D::prepareGpu() {
    const bool onGpu = config.simulation == EmitterConfig2D::Simulation::Gpu && simulation->isAvailable();
    if (castsRays()) {
        requireWorld(*collisionWorld, onGpu);
    }

    if (!onGpu) {
        if (config.simulation == EmitterConfig2D::Simulation::Gpu) {
            simulation->noteCpuSimulation();
        }

        gpuParticles.reset();
        heldBursts.clear();
        return false;
    }

    if (const std::size_t most = simulation->getMaxParticles(config.trail.length); config.maxParticles > most) {
        simulation->noteFewerParticles(config.maxParticles, most);
        config.maxParticles = most;
    }

    particles.forEachArray([](auto& values) { values = {}; });
    particles.trails = {};
    moduleViews = {};
    const GpuEmitter2D::Derived derived{.frames = frames, .shapeWeights = shapeWeights, .flatten = flatten, .seed = seed};
    if (gpuParticles) {
        gpuParticles->configure(config, derived);
        return true;
    }

    gpuParticles = std::make_unique<GpuEmitter2D>(*simulation, config, derived);
    gpuParticles->setCollisionWorld(collisionWorld.get(), collisionMask);
    gpuParticles->setCollisionField(collisionField.get());
    return true;
}

void ParticleEmitter2D::writeGpuInputs() {
    if (gpuParticles) {
        gpuParticles->writeInputs(config, {.frames = frames, .shapeWeights = shapeWeights, .flatten = flatten, .seed = seed});
    }
}

void ParticleEmitter2D::placeOnGpu() const {
    gpuParticles->setPlace({.position = position, .scale = scale, .rotation = rotation, .mirrored = mirrored, .slide = math::Noise2D::slide(clock * config.turbulence.speed, 0.0), .center = getCenter(), .origin = getOrigin()});
}

EmitterConfig2D::Simulation ParticleEmitter2D::getSimulation() const noexcept {
    return gpuParticles ? EmitterConfig2D::Simulation::Gpu : EmitterConfig2D::Simulation::Cpu;
}

std::size_t ParticleEmitter2D::getGpuCount() const noexcept {
    return gpuParticles->getCount();
}

std::span<const math::Vec2> ParticleEmitter2D::getPositions() const {
    if (gpuParticles) {
        throw std::logic_error("A particle emitter that simulates on the GPU keeps its particles on the GPU, so the CPU reads none of their positions. Simulate the emitter on the CPU to read its particles.");
    }

    return particles.positions;
}

// The arrays reserve their memory for `maxParticles` above, or keep the particles that live past a smaller maximum, and never grow past it, so the views stay over their memory until the next configuration.
void ParticleEmitter2D::prepareModuleViews() {
    if (config.modules.empty()) {
        moduleViews = {};
        return;
    }

    const std::size_t capacity = std::max(config.maxParticles, getCount());
    moduleViews[0] = varn::dataview::DataView::wrap(particles.positions.data(), capacity * sizeof(math::Vec2), {});
    moduleViews[1] = varn::dataview::DataView::wrap(particles.velocities.data(), capacity * sizeof(math::Vec2), {});
    moduleViews[2] = varn::dataview::DataView::wrap(particles.ages.data(), capacity * sizeof(float), {});
    moduleViews[3] = varn::dataview::DataView::wrap(particles.lifetimes.data(), capacity * sizeof(float), {});
    moduleViews[4] = varn::dataview::DataView::wrap(particles.rotations.data(), capacity * sizeof(float), {});
    moduleViews[5] = varn::dataview::DataView::wrap(particles.spins.data(), capacity * sizeof(float), {});
    moduleViews[6] = varn::dataview::DataView::wrap(particles.startSizes.data(), capacity * sizeof(float), {});
    moduleViews[7] = varn::dataview::DataView::wrap(particles.endSizes.data(), capacity * sizeof(float), {});
    moduleViews[8] = varn::dataview::DataView::wrap(particles.tints.data(), capacity * sizeof(math::Color), {});

    moduleOptions.clear();
    for (const EmitterConfig2D::Module& module : config.modules) {
        moduleOptions.push_back(haylen::particles::ModuleOptions::resolve(module));
    }

    if (moduleKey == 0) {
        moduleKey = haylen::particles::EmitterKeys::next();
    }
}

void ParticleEmitter2D::requireModule(const EmitterConfig2D::Module& module) {
    if (module.lifetime.isEnded()) {
        throw std::logic_error(std::format("The particle module \"{}\" left its registry while an emitter still named it. Remove a module once the emitters that name it ended.", module.name));
    }
}

void ParticleEmitter2D::runModules(float deltaSeconds) {
    if (config.modules.empty()) {
        return;
    }

    Module2DClient::Step moduleStep{
        .deltaSeconds = deltaSeconds,
        .count = static_cast<std::uint32_t>(getCount()),
        .center = getCenter(),
        .positions = moduleViews[0].handle(),
        .velocities = moduleViews[1].handle(),
        .ages = moduleViews[2].handle(),
        .lifetimes = moduleViews[3].handle(),
        .emitter = moduleKey,
        .options = {},
        .rotations = moduleViews[4].handle(),
        .spins = moduleViews[5].handle(),
        .startSizes = moduleViews[6].handle(),
        .endSizes = moduleViews[7].handle(),
        .tints = moduleViews[8].handle(),
    };
    for (std::size_t index = 0; index < config.modules.size(); ++index) {
        const EmitterConfig2D::Module& module = config.modules[index];
        requireModule(module);
        moduleStep.options = moduleOptions[index];
        module.client.update(moduleStep);
    }
}

// Polygons spawn inside their triangles and polylines along their segments, each picked by its share of the area or the length.
void ParticleEmitter2D::prepareShape() {
    shapeWeights.clear();
    const std::vector<math::Vec2>& points = config.shapePoints;
    float total = 0.0F;
    if (config.shape == EmitterConfig2D::Shape::Polygon) {
        const std::vector<std::uint32_t> triangles = math::Geometry2D::triangulate(points);
        for (std::size_t index = 0; index + 2 < triangles.size(); index += 3) {
            const math::Vec2 a = points[triangles[index]];
            total += std::fabs(math::Vec2::cross(points[triangles[index + 1]] - a, points[triangles[index + 2]] - a)) * 0.5F;
            shapeWeights.push_back(total);
            shapeWeights.push_back(static_cast<float>(triangles[index]));
            shapeWeights.push_back(static_cast<float>(triangles[index + 1]));
            shapeWeights.push_back(static_cast<float>(triangles[index + 2]));
        }
    } else if (config.shape == EmitterConfig2D::Shape::Polyline) {
        for (std::size_t index = 0; index + 1 < points.size(); ++index) {
            total += math::Vec2::distance(points[index], points[index + 1]);
            shapeWeights.push_back(total);
        }
    }
}

// Sub-emitters that keep their effect keep their emitter and its live particles.
void ParticleEmitter2D::prepareSubEmitters(const std::vector<EmitterConfig2D::SubEmitter>& previous) {
    std::vector<std::unique_ptr<ParticleEmitter2D>> kept(config.subEmitters.size());
    for (std::size_t index = 0; index < config.subEmitters.size(); ++index) {
        const EmitterConfig2D::SubEmitter& sub = config.subEmitters[index];
        if (index < previous.size() && previous[index].config == sub.config && previous[index].inheritColor == sub.inheritColor && index < children.size() && children[index]->config.simulation == config.simulation) {
            kept[index] = std::move(children[index]);
            continue;
        }

        EmitterConfig2D child = *sub.config;
        child.localSpace = false;
        child.prewarm = 0.0F;
        child.delay = 0.0F;
        child.light.reset();
        child.simulation = config.simulation;
        auto made = std::make_unique<ParticleEmitter2D>(std::move(child), seed * 31U + index + 1U, simulation);
        made->emitting = false;
        made->inheritsColor = sub.inheritColor;
        made->prepare();
        made->setCollisionWorld(collisionWorld, {.mask = collisionMask});
        made->setCollisionField(collisionField);
        kept[index] = std::move(made);
    }

    children = std::move(kept);
}

void ParticleEmitter2D::restart() {
    clear();
    time = 0.0;
    delayLeft = config.delay;
    clock = 0.0;
    trailClock.restart();
    nextBurst = 0;
    spawned = 0;
    peakCount = 0;
    prewarmed = false;
    emitting = true;
    if (gpuParticles) {
        gpuParticles->clear(true);
    }

    if (children.size() != config.subEmitters.size()) {
        prepareSubEmitters({});
    }
}

void ParticleEmitter2D::prewarm() {
    if (prewarmed) {
        return;
    }

    prewarmed = true;
    previousPosition = position;

    for (float elapsed = 0.0F; elapsed < config.prewarm; elapsed += kPrewarmStep) {
        step(std::min(kPrewarmStep, config.prewarm - elapsed), nullptr);
    }
}

bool ParticleEmitter2D::isAlive() const noexcept {
    const bool holds = gpuParticles ? gpuParticles->mayHaveParticles() : getCount() > 0;
    return emitting || holds || !heldBursts.empty() || std::any_of(children.begin(), children.end(), [](const std::unique_ptr<ParticleEmitter2D>& child) { return child->isAlive(); });
}

math::Vec2 ParticleEmitter2D::getCenter() const noexcept {
    return config.localSpace ? math::Vec2{} : position;
}

math::Vec2 ParticleEmitter2D::getOrigin() const noexcept {
    return config.localSpace ? position : math::Vec2{};
}

float ParticleEmitter2D::pick(math::FloatRange range) {
    return range.min == range.max ? range.min : random.range(range.min, range.max);
}

std::size_t ParticleEmitter2D::pick(EmitterConfig2D::CountRange range) {
    if (range.min == range.max) {
        return range.min;
    }

    return range.min + static_cast<std::size_t>(random.nextU64() % (range.max - range.min + 1));
}

void ParticleEmitter2D::setAttractor(std::size_t index, math::Vec2 value) {
    if (index >= config.attractors.size()) {
        throw std::out_of_range("The particle emitter has no attractor at that index.");
    }

    config.attractors[index].position = value;
    writeGpuInputs();
    ++changes;
}

void ParticleEmitter2D::setShapePoints(std::vector<math::Vec2> points) {
    EmitterConfig2D next = config;
    next.shapePoints = std::move(points);
    validateShape(next);
    config.shapePoints = std::move(next.shapePoints);
    prepareShape();
    writeGpuInputs();
    ++changes;
}

// The particles of the GPU read the parts of the shapes of the world, and those of the CPU cast rays through it.
void ParticleEmitter2D::requireWorld(const physics2d::PhysicsWorld2D& world, bool onGpu) {
    const physics2d::PhysicsCapabilities2D& capabilities = world.getCapabilities();
    if (onGpu) {
        world.requireCapability(capabilities.shapeParts, physics2d::Simulation2DClient::kWithoutShapeParts);
    } else {
        world.requireCapability(capabilities.rayQueries, physics2d::Simulation2DClient::kWithoutRayQueries);
    }
}

void ParticleEmitter2D::setCollisionWorld(std::shared_ptr<physics2d::PhysicsWorld2D> world, const CollisionWorldOptions& options) {
    if (world && config.collision.type == EmitterConfig2D::Collision::Type::World) {
        requireWorld(*world, gpuParticles != nullptr);
    }

    collisionWorld = std::move(world);
    collisionMask = options.mask;
    if (gpuParticles) {
        gpuParticles->setCollisionWorld(collisionWorld.get(), collisionMask);
    }

    for (const std::unique_ptr<ParticleEmitter2D>& child : children) {
        child->setCollisionWorld(collisionWorld, options);
    }

    ++changes;
}

void ParticleEmitter2D::setCollisionField(std::shared_ptr<const graphics2d::DistanceField2D> field) {
    collisionField = std::move(field);
    if (gpuParticles) {
        gpuParticles->setCollisionField(collisionField.get());
    }

    for (const std::unique_ptr<ParticleEmitter2D>& child : children) {
        child->setCollisionField(collisionField);
    }

    ++changes;
}

// World collision casts each new particle from where it was born, over the seconds it lived since then. A particle that already hit a surface on that way fires the sub-emitters of its hit, since its next step forgets the hit.
void ParticleEmitter2D::spawn(std::size_t count, math::Vec2 from, math::Vec2 to, math::Vec2 inherited, math::Color tint, float span, float rest) {
    const std::size_t room = config.maxParticles - std::min(getCount(), config.maxParticles);
    const std::size_t made = std::min(count, room);
    const std::size_t firstBorn = getCount();
    const bool moves = span + rest > 0.0F;
    const bool casts = moves && castsRays();
    previousPositions.clear();
    for (std::size_t index = 0; index < made; ++index) {
        const float share = static_cast<float>(index + 1) / static_cast<float>(made);
        spawnParticle(math::Vec2::lerp(from, to, share), inherited, tint);
        const std::size_t born = getCount() - 1;
        if (casts) {
            previousPositions.push_back(particles.positions[born]);
        }

        const float lived = rest + span * (1.0F - share);
        if (lived > 0.0F) {
            simulate(lived, born, born + 1);
        }

        for (std::size_t sub = 0; sub < config.subEmitters.size(); ++sub) {
            if (config.subEmitters[sub].trigger == EmitterConfig2D::SubEmitter::Trigger::Birth) {
                trigger(sub, born, lived);
            }
        }
    }

    if (casts && getCount() > firstBorn) {
        collideWithWorld(firstBorn);
    }

    if (moves) {
        runHitTriggers(firstBorn);
    }
}

// Picks a point of the spawn area before the emitter turns and scales it.
math::Vec2 ParticleEmitter2D::pickShapePoint(std::size_t& pixel) {
    using Shape = EmitterConfig2D::Shape;
    const math::Vec2 size = config.shapeSize;
    const float thickness = config.shapeThickness > 0.0F ? random.range(-0.5F, 0.5F) * config.shapeThickness : 0.0F;
    switch (config.shape) {
    case Shape::Point:
    case Shape::Cone:
        return {};
    case Shape::Circle: {
        // The square root keeps the density even across the disc.
        const float angle = random.range(0.0F, math::Math::kTau);
        return math::Vec2::fromAngle(angle, size.x * std::sqrt(random.nextFloat()));
    }
    case Shape::Ring:
        return math::Vec2::fromAngle(random.range(0.0F, math::Math::kTau), size.x + thickness);
    case Shape::Rectangle:
        return {random.range(-size.x, size.x), random.range(-size.y, size.y)};
    case Shape::Ellipse: {
        const float angle = random.range(0.0F, math::Math::kTau);
        const math::Vec2 unit = math::Vec2::fromAngle(angle, std::sqrt(random.nextFloat()));
        return {unit.x * size.x, unit.y * size.y};
    }
    case Shape::RectangleEdge: {
        // A walk along the outline from the top-left corner picks each side by its length.
        float along = random.range(0.0F, 4.0F * (size.x + size.y));
        const std::array<std::pair<math::Vec2, math::Vec2>, 4> sides{{{{-size.x, -size.y}, {1.0F, 0.0F}}, {{size.x, -size.y}, {0.0F, 1.0F}}, {{size.x, size.y}, {-1.0F, 0.0F}}, {{-size.x, size.y}, {0.0F, -1.0F}}}};
        for (std::size_t side = 0; side < sides.size(); ++side) {
            const float length = side % 2 == 0 ? size.x * 2.0F : size.y * 2.0F;
            if (along <= length || side == 3) {
                const auto& [corner, direction] = sides[side];
                return corner + direction * along + math::Vec2{-direction.y, direction.x} * thickness;
            }

            along -= length;
        }

        return {};
    }
    case Shape::Arc:
        return math::Vec2::fromAngle(random.range(config.shapeArc.min, config.shapeArc.max), size.x + thickness);
    case Shape::Polygon: {
        const float target = random.range(0.0F, shapeWeights[shapeWeights.size() - 4]);
        std::size_t triangle = 0;
        while (triangle + 4 < shapeWeights.size() && shapeWeights[triangle] < target) {
            triangle += 4;
        }

        const math::Vec2 a = config.shapePoints[static_cast<std::size_t>(shapeWeights[triangle + 1])];
        const math::Vec2 b = config.shapePoints[static_cast<std::size_t>(shapeWeights[triangle + 2])];
        const math::Vec2 c = config.shapePoints[static_cast<std::size_t>(shapeWeights[triangle + 3])];
        float u = random.nextFloat();
        float v = random.nextFloat();
        if (u + v > 1.0F) {
            u = 1.0F - u;
            v = 1.0F - v;
        }

        return a + (b - a) * u + (c - a) * v;
    }
    case Shape::Polyline: {
        const float target = random.range(0.0F, shapeWeights.back());
        const auto found = std::lower_bound(shapeWeights.begin(), shapeWeights.end(), target);
        const auto segment = static_cast<std::size_t>(std::min<std::ptrdiff_t>(found - shapeWeights.begin(), static_cast<std::ptrdiff_t>(shapeWeights.size()) - 1));
        const math::Vec2 from = config.shapePoints[segment];
        const math::Vec2 to = config.shapePoints[segment + 1];
        const math::Vec2 along = math::Vec2::lerp(from, to, random.nextFloat());
        if (to == from) {
            return along;
        }

        return along + (to - from).getNormalized().getPerpendicular() * thickness;
    }
    case Shape::Image: {
        const ImageShape2D& image = *config.shapeImage;
        pixel = static_cast<std::size_t>(random.nextU64() % image.getPoints().size());
        const math::Vec2 scaleOfPixel = size.isZero() ? math::Vec2{1.0F, 1.0F} : size / image.getSize();
        const math::Vec2 jitter{random.range(-0.5F, 0.5F), random.range(-0.5F, 0.5F)};
        const math::Vec2 point = image.getPoints()[pixel] + jitter;
        return {point.x * scaleOfPixel.x, point.y * scaleOfPixel.y};
    }
    }

    return {};
}

ParticleEmitter2D::Spawn ParticleEmitter2D::pickSpawn() {
    using Mode = EmitterConfig2D::DirectionMode;
    Spawn result;
    const math::Vec2 point = pickShapePoint(result.pixel);
    const float side = getSide();
    result.offset = mirror(point).rotated(config.shapeAngle * side + rotation) * scale;
    const float jitter = random.range(-config.spread, config.spread) * 0.5F * side;
    const float outward = result.offset.isZero() ? mirror(random.range(0.0F, math::Math::kTau)) : result.offset.getAngle();
    switch (config.directionMode) {
    case Mode::Fixed:
        result.angle = mirror(config.direction) + rotation + jitter;
        break;
    case Mode::Outward:
        result.angle = outward + jitter;
        break;
    case Mode::Inward:
        result.angle = outward + math::Math::kPi + jitter;
        break;
    case Mode::Tangent:
        result.angle = outward + math::Math::kPi * 0.5F * side + jitter;
        break;
    }

    if (config.shape == EmitterConfig2D::Shape::Cone) {
        result.offset = math::Vec2::fromAngle(result.angle, config.shapeSize.x * scale * std::sqrt(random.nextFloat()));
    }

    return result;
}

math::Color ParticleEmitter2D::pickTint(std::size_t pixel) {
    if (config.colorFromImage && config.shape == EmitterConfig2D::Shape::Image) {
        return config.shapeImage->getColors()[pixel];
    }

    const std::vector<math::Color>& tints = config.tints;
    if (tints.empty()) {
        return math::Color::white();
    }

    switch (config.tintMode) {
    case EmitterConfig2D::TintMode::Random:
        return tints[static_cast<std::size_t>(random.nextU64() % tints.size())];
    case EmitterConfig2D::TintMode::Cycle:
        return tints[spawned % tints.size()];
    case EmitterConfig2D::TintMode::CycleTime:
        break;
    }

    return tints[std::min(static_cast<std::size_t>(getCycleProgress() * static_cast<float>(tints.size())), tints.size() - 1)];
}

float ParticleEmitter2D::getCycleProgress() const noexcept {
    return static_cast<float>(config.cycle != EmitterConfig2D::Cycle::Endless ? time / config.duration : time - std::floor(time));
}

void ParticleEmitter2D::spawnParticle(math::Vec2 origin, math::Vec2 inherited, math::Color tint) {
    const Spawn placed = pickSpawn();
    const float side = getSide();
    const float speed = pick(config.speed) * scale;
    const float startSize = pick(config.startSize) * scale;
    particles.positions.push_back(config.localSpace ? placed.offset : origin + placed.offset);
    particles.velocities.push_back(math::Vec2::fromAngle(placed.angle, speed) + inherited);
    particles.ages.push_back(0.0F);
    particles.lifetimes.push_back(pick(config.lifetime));
    particles.startSizes.push_back(startSize);
    particles.endSizes.push_back(config.endSizeScale ? startSize * pick(*config.endSizeScale) : pick(config.endSize) * scale);
    // The motion of an aligned particle turns with the emitter already.
    particles.rotations.push_back(pick(config.rotation) * side + (config.alignToVelocity ? 0.0F : rotation));
    particles.spins.push_back(pick(config.spin) * side);
    particles.radial.push_back(pick(config.radialAcceleration) * scale);
    particles.tangential.push_back(pick(config.tangentialAcceleration) * scale * side);
    particles.flags.push_back(mirrored ? kMirrored : std::uint8_t{0});

    if (usesTints) {
        particles.tints.push_back(pickTint(placed.pixel) * tint);
    }

    if (usesAspects) {
        particles.aspects.push_back(pick(config.aspect));
    }

    if (usesFrameStarts) {
        particles.frames.push_back(frames.empty() ? 0U : static_cast<std::uint32_t>(random.nextU64() % frames.size()));
    }

    if (config.trail.length > 0) {
        particles.trailCounts.push_back(0);
        particles.trails.resize(particles.trails.size() + config.trail.length);
    }

    ++spawned;
}

void ParticleEmitter2D::burst(std::size_t count) {
    ++changes;
    placeChildren();
    if (gpuParticles) {
        const HeldBurst burst{.count = count, .position = position, .velocity = velocity};
        if (isWaiting()) {
            heldBursts.push_back(burst);
        } else {
            burstGpu(burst);
        }

        return;
    }

    spawn(count, position, position, velocity * config.inheritVelocity, math::Color::white(), 0.0F, 0.0F);
    liveParticles.set(getCount());
}

// A burst spawns where it was asked for, while the particles of a local space emitter follow it.
void ParticleEmitter2D::burstGpu(const HeldBurst& burst) {
    const math::Vec2 at = config.localSpace ? position : burst.position;
    placeOnGpu();
    gpuParticles->burst({.count = burst.count, .from = at, .to = at, .inherited = burst.velocity * config.inheritVelocity}, getCycleProgress(), static_cast<std::uint32_t>(random.nextU64()));
    for (std::size_t sub = 0; sub < children.size(); ++sub) {
        children[sub]->spawnGpuBirths(*gpuParticles, sub);
    }
}

// Spawns the particles of a sub-emitter where a particle of this emitter was `lived` seconds ago, with the velocity and the color it passes on, and they move for that time.
void ParticleEmitter2D::trigger(std::size_t subEmitter, std::size_t index, float lived) {
    const EmitterConfig2D::SubEmitter& sub = config.subEmitters[subEmitter];
    if (sub.probability < 1.0F && !random.chance(sub.probability)) {
        return;
    }

    const std::size_t count = pick(sub.count);
    const math::Vec2 velocityNow = getVelocity(index);
    ParticleEmitter2D& child = *children[subEmitter];
    const math::Vec2 at = child.liftFromPlane(placeOnPlane(getOrigin() + particles.positions[index] - velocityNow * lived));
    const math::Vec2 inherited = velocityNow * sub.inheritVelocity;
    const math::Color tint = sub.inheritColor ? particleColor(index) : math::Color::white();
    child.spawn(count, at, at, inherited, tint, 0.0F, lived);
}

// The sub-emitters stand, scale, turn and mirror with this emitter, so what their effects set relative to the emitter, such as a floor or a pull, lies around it.
void ParticleEmitter2D::placeChildren() noexcept {
    for (const std::unique_ptr<ParticleEmitter2D>& child : children) {
        child->position = position;
        child->scale = scale;
        child->rotation = rotation;
        child->mirrored = mirrored;
        child->placeChildren();
    }
}

void ParticleEmitter2D::update(float deltaSeconds) {
    if (isWaiting()) {
        hold();
    } else {
        advance(deltaSeconds, nullptr);
    }
}

void ParticleEmitter2D::update(float deltaSeconds, core::JobSystem& jobs) {
    if (isWaiting()) {
        hold();
    } else {
        advance(deltaSeconds, &jobs);
    }
}

// Every sub-emitter is asked, so the programs of all of them compile side by side.
bool ParticleEmitter2D::isWaiting() {
    bool waiting = gpuParticles && !gpuParticles->isReady();
    for (const std::unique_ptr<ParticleEmitter2D>& child : children) {
        waiting = child->isWaiting() || waiting;
    }

    return waiting;
}

void ParticleEmitter2D::hold() noexcept {
    previousPosition = position;
}

// The particles of a local space stand relative to the emitter already, and those of an emitter on the GPU stay where they are.
void ParticleEmitter2D::moveParticles(math::Vec2 offset) noexcept {
    if (!config.localSpace) {
        for (std::vector<math::Vec2>* points : {&particles.positions, &particles.trails}) {
            for (math::Vec2& point : *points) {
                point += offset;
            }
        }
    }

    for (const std::unique_ptr<ParticleEmitter2D>& child : children) {
        child->moveParticles(offset);
    }
}

void ParticleEmitter2D::turnParticles(math::Vec2 around, float turn, bool whole) noexcept {
    if (whole) {
        const math::Vec2 center = config.localSpace ? math::Vec2{} : around;
        for (std::vector<math::Vec2>* points : {&particles.positions, &particles.trails}) {
            for (math::Vec2& point : *points) {
                point = center + (point - center).rotated(turn);
            }
        }

        for (math::Vec2& motion : particles.velocities) {
            motion = motion.rotated(turn);
        }
    }

    // The motion of an aligned particle turns its picture already.
    if (!config.alignToVelocity) {
        for (float& angle : particles.rotations) {
            angle += turn;
        }
    }

    for (const std::unique_ptr<ParticleEmitter2D>& child : children) {
        child->turnParticles(around, turn, whole);
    }
}

void ParticleEmitter2D::carry(float turn) noexcept {
    if (turn != 0.0F) {
        turnParticles(previousPosition, turn, turnsWhole());
    }

    moveParticles(position - previousPosition);
    hold();
}

bool ParticleEmitter2D::isSameTurned() const noexcept {
    using Shape = EmitterConfig2D::Shape;
    const bool round = config.shape == Shape::Point || config.shape == Shape::Circle || config.shape == Shape::Ring || config.shape == Shape::Cone;
    const bool everywhere = config.directionMode != EmitterConfig2D::DirectionMode::Fixed || config.spread >= kFullSpread;
    const bool still = (!config.light || config.light->offset.isZero()) && config.modules.empty();

    // clang-format off
    return round && everywhere && still
        && std::ranges::none_of(config.attractors, [](const EmitterConfig2D::Attractor& attractor) { return attractor.space == EmitterConfig2D::Attractor::Space::Emitter && !attractor.position.isZero(); })
        && std::ranges::all_of(children, [](const std::unique_ptr<ParticleEmitter2D>& child) { return child->isSameTurned(); });
    // clang-format on
}

bool ParticleEmitter2D::turnsWhole() const noexcept {
    const bool still = config.gravity.isZero() && config.turbulence.strength == 0.0F && config.collision.type == EmitterConfig2D::Collision::Type::None && !config.bounds && config.tilt == 0.0F && config.modules.empty();

    // clang-format off
    return still
        && std::ranges::none_of(config.attractors, [](const EmitterConfig2D::Attractor& attractor) { return attractor.space == EmitterConfig2D::Attractor::Space::World; })
        && std::ranges::all_of(children, [](const std::unique_ptr<ParticleEmitter2D>& child) { return child->turnsWhole(); });
    // clang-format on
}

float ParticleEmitter2D::getSettleSeconds() const noexcept {
    float below = 0.0F;
    for (const std::unique_ptr<ParticleEmitter2D>& child : children) {
        below = std::max(below, child->getSettleSeconds());
    }

    const float cycle = config.cycle == EmitterConfig2D::Cycle::Endless ? (firings.empty() ? 0.0F : firings.back().time) : config.duration;
    return config.delay + cycle + config.lifetime.max + (config.trail.length > 0 ? config.trail.lifetime : 0.0F) + below;
}

void ParticleEmitter2D::requireStep(float deltaSeconds) const {
    if (!(deltaSeconds >= 0.0F && std::isfinite(deltaSeconds))) {
        throw std::invalid_argument("The time of an update of a particle emitter must be a finite number of seconds of 0 or more.");
    }

    if (!position.isFinite() || !std::isfinite(scale) || !std::isfinite(rotation)) {
        throw std::invalid_argument("The position, the scale and the rotation of a particle emitter must be finite numbers.");
    }
}

// The bursts that the emitter held come before the time that starts to run, as they came before it.
void ParticleEmitter2D::advance(float deltaSeconds, core::JobSystem* jobs) {
    requireStep(deltaSeconds);
    placeChildren();
    for (const HeldBurst& burst : heldBursts) {
        burstGpu(burst);
    }

    heldBursts.clear();
    prewarm();
    step(deltaSeconds, jobs);
}

void ParticleEmitter2D::step(float deltaSeconds, core::JobSystem* jobs) {
    if (gpuParticles) {
        stepGpu(deltaSeconds);
        return;
    }

    // The sub-emitters move first, so the particles that this step spawns in them start at the moment of the step that spawned them.
    for (const std::unique_ptr<ParticleEmitter2D>& child : children) {
        child->step(deltaSeconds, jobs);
    }

    velocity = deltaSeconds > 0.0F ? (position - previousPosition) / deltaSeconds : math::Vec2{};
    clock += deltaSeconds;
    const bool casts = castsRays();
    if (casts) {
        previousPositions.assign(particles.positions.begin(), particles.positions.end());
    }

    if (jobs == nullptr) {
        simulate(deltaSeconds, 0, getCount());
    } else {
        // clang-format off
        jobs->parallelFor(0, getCount(), kParallelGrain, [this, deltaSeconds](std::size_t begin, std::size_t end) {
            simulate(deltaSeconds, begin, end);
        });
        // clang-format on
    }

    if (casts) {
        collideWithWorld(0);
    }

    runModules(deltaSeconds);
    runHitTriggers(0);
    runAliveTriggers(deltaSeconds);
    removeExpired();

    emit(deltaSeconds);
    sampleTrails(deltaSeconds);
    previousPosition = position;
    peakCount = std::max(peakCount, getCount());
    liveParticles.set(getCount());
}

// The step on the GPU follows the step on the CPU: the sub-emitters move first, the emitter plans its emission and the GPU moves, ends and spawns its particles, and then the sub-emitters spawn what the particles of this step asked for.
void ParticleEmitter2D::stepGpu(float deltaSeconds) {
    for (const std::unique_ptr<ParticleEmitter2D>& child : children) {
        child->stepGpu(deltaSeconds);
    }

    std::ranges::for_each(config.modules, requireModule);
    velocity = deltaSeconds > 0.0F ? (position - previousPosition) / deltaSeconds : math::Vec2{};
    clock += deltaSeconds;
    const Emission emission = planEmission(deltaSeconds);
    const std::size_t trailPoints = trailClock.advance(deltaSeconds, config.trail.lifetime, config.trail.length);
    const math::Vec2 inherited = velocity * config.inheritVelocity;
    const std::array<GpuEmitter2D::Request, 2> requests{{
        {.count = emission.bursts, .from = position, .to = position, .inherited = inherited},
        {.count = emission.spread, .from = previousPosition, .to = position, .inherited = inherited, .span = emission.span, .rest = emission.rest},
    }};
    placeOnGpu();
    gpuParticles->step(deltaSeconds, requests, getCycleProgress(), static_cast<std::uint32_t>(random.nextU64()), trailPoints);
    for (std::size_t sub = 0; sub < children.size(); ++sub) {
        children[sub]->spawnGpuBirths(*gpuParticles, sub);
    }

    previousPosition = position;
    peakCount = std::max(peakCount, getCount());
    liveParticles.set(getCount());
}

// The births of a sub-emitter fire the sub-emitters of its own births in turn.
void ParticleEmitter2D::spawnGpuBirths(const GpuEmitter2D& parent, std::size_t subEmitter) {
    placeOnGpu();
    gpuParticles->spawnFrom(parent, subEmitter, getCycleProgress(), static_cast<std::uint32_t>(random.nextU64()));
    for (std::size_t sub = 0; sub < children.size(); ++sub) {
        children[sub]->spawnGpuBirths(*gpuParticles, sub);
    }
}

// Moves the particles of one chunk. Everything here only touches the particles of the chunk, so chunks run on any thread.
void ParticleEmitter2D::simulate(float deltaSeconds, std::size_t begin, std::size_t end) noexcept {
    const float damping = std::exp(-config.damping * deltaSeconds);
    const math::Vec2 center = getCenter();
    const math::Vec2 gravity = (config.localSpace ? mirror(config.gravity) : config.gravity) * scale;
    const EmitterConfig2D::Turbulence& turbulence = config.turbulence;
    // The noise slides to the right for the push along x and down for the push along y.
    const double flow = clock * turbulence.speed;
    const math::Noise2D::Slide along = math::Noise2D::slide(flow, 0.0);
    const math::Noise2D::Slide down = math::Noise2D::slide(0.0, flow);
    const bool sticks = usesHits;
    const EmitterConfig2D::Collision& collision = config.collision;
    const graphics2d::DistanceField2D* field = collision.type == EmitterConfig2D::Collision::Type::Field ? collisionField.get() : nullptr;
    const math::Rect2D walls = mirror(collision.area);
    const math::Rect2D bounds = mirror(config.bounds.value_or(math::Rect2D{}));
    const math::Vec2 origin = getOrigin();
    for (std::size_t index = begin; index < end; ++index) {
        particles.ages[index] += deltaSeconds;
        if (sticks) {
            particles.flags[index] &= static_cast<std::uint8_t>(~(kHit | kWrapped));
            if ((particles.flags[index] & kStuck) != 0) {
                continue;
            }
        }

        math::Vec2& point = particles.positions[index];
        math::Vec2& motion = particles.velocities[index];
        math::Vec2 acceleration = gravity;
        // A particle right on the center, or one that a module or a strong pull threw past the range of its numbers, has no way out of the center or around it, so neither acceleration moves it there.
        const math::Vec2 away = point - center;
        if ((particles.radial[index] != 0.0F || particles.tangential[index] != 0.0F) && away.isFinite() && !away.isZero()) {
            const math::Vec2 outward = away.getNormalized();
            acceleration += outward * particles.radial[index] + math::Vec2{-outward.y, outward.x} * particles.tangential[index];
        }

        if (turbulence.strength != 0.0F) {
            const math::Vec2 sample = (config.localSpace ? point + position : point) * turbulence.frequency;
            acceleration += math::Vec2{noise.simplex(sample.x, sample.y, along), noise.simplex(sample.x - 37.1F, sample.y + 11.3F, down)} * (turbulence.strength * scale);
        }

        for (const EmitterConfig2D::Attractor& attractor : config.attractors) {
            const math::Vec2 world = attractor.space == EmitterConfig2D::Attractor::Space::World ? attractor.position : position + mirror(attractor.position).rotated(rotation) * scale;
            const math::Vec2 toward = world - (config.localSpace ? position : math::Vec2{}) - point;
            const float distance = toward.getLength();
            if (attractor.killRadius > 0.0F && distance <= attractor.killRadius * scale) {
                particles.ages[index] = particles.lifetimes[index];
                break;
            }

            const float reach = attractor.radius * scale;
            if (distance > 0.0F && distance < reach) {
                acceleration += toward / distance * (attractor.strength * scale * (1.0F - distance / reach));
            }
        }

        const float life = std::min(particles.ages[index] / particles.lifetimes[index], 1.0F);
        motion = (motion + acceleration * deltaSeconds) * damping;
        point += motion * (easeDown(config.speedCurve, life) * deltaSeconds);
        particles.rotations[index] += particles.spins[index] * (easeDown(config.spinCurve, life) * deltaSeconds);

        if (collision.type == EmitterConfig2D::Collision::Type::Floor) {
            const float floor = center.y + collision.y * scale - getContactRadius(index, life);
            if (point.y > floor) {
                collide(index, {point.x, floor}, {0.0F, -1.0F});
            }
        } else if (collision.type == EmitterConfig2D::Collision::Type::Bounds) {
            const float reach = getContactRadius(index, life);
            const math::Rect2D area{center.x + walls.x * scale + reach, center.y + walls.y * scale + reach, walls.width * scale - reach * 2.0F, walls.height * scale - reach * 2.0F};
            if (point.x < area.getLeft()) {
                collide(index, {area.getLeft(), point.y}, {1.0F, 0.0F});
            } else if (point.x > area.getRight()) {
                collide(index, {area.getRight(), point.y}, {-1.0F, 0.0F});
            }

            if (point.y < area.getTop()) {
                collide(index, {point.x, area.getTop()}, {0.0F, 1.0F});
            } else if (point.y > area.getBottom()) {
                collide(index, {point.x, area.getBottom()}, {0.0F, -1.0F});
            }
        } else if (field != nullptr) {
            // A particle nearer to a shape than its contact radius moves out along the field until it touches the shape.
            const math::Vec2 world = origin + point;
            const float gap = field->getDistance(world) - getContactRadius(index, life);
            const math::Vec2 normal = gap < 0.0F ? field->getNormal(world) : math::Vec2{};
            if (!normal.isZero()) {
                collide(index, point - normal * gap, normal);
            }
        }

        if (config.bounds) {
            const math::Rect2D area{center.x + bounds.x * scale, center.y + bounds.y * scale, bounds.width * scale, bounds.height * scale};
            if (!area.contains(point)) {
                if (config.boundsMode == EmitterConfig2D::BoundsMode::Kill) {
                    particles.ages[index] = particles.lifetimes[index];
                } else {
                    point.x = area.x + std::fmod(std::fmod(point.x - area.x, area.width) + area.width, area.width);
                    point.y = area.y + std::fmod(std::fmod(point.y - area.y, area.height) + area.height, area.height);
                    if (sticks) {
                        particles.flags[index] |= kWrapped;
                    }

                    // The trail starts again on this side, so no ribbon runs across the bounds.
                    if (config.trail.length > 0) {
                        particles.trailCounts[index] = 0;
                    }
                }
            }
        }
    }
}

// Places a particle against the surface it hit and bounces, sticks or kills it. A slow hit only stops a particle that bounces.
void ParticleEmitter2D::collide(std::size_t index, math::Vec2 contact, math::Vec2 normal) noexcept {
    using Result = EmitterConfig2D::Collision::Result;
    const EmitterConfig2D::Collision& collision = config.collision;
    math::Vec2& motion = particles.velocities[index];
    particles.positions[index] = contact;
    const float into = math::Vec2::dot(motion, normal);
    const float resting = collision.result == Result::Bounce ? kRestingSpeed * scale : 0.0F;
    if (into >= -resting) {
        motion -= normal * std::min(into, 0.0F);
        return;
    }

    particles.flags[index] |= kHit;
    particles.ages[index] += collision.lifeLoss * particles.lifetimes[index];

    switch (collision.result) {
    case Result::Bounce: {
        const math::Vec2 along = motion - normal * into;
        motion = along * (1.0F - collision.friction) - normal * (into * collision.bounce);
        break;
    }
    case Result::Stick:
        // A particle that stops has no motion left to point along, so it keeps the angle it hit at.
        if (config.alignToVelocity) {
            particles.rotations[index] += motion.getAngle();
        }

        motion = {};
        particles.flags[index] |= kStuck;
        break;
    case Result::Die:
        particles.ages[index] = particles.lifetimes[index];
        break;
    }
}

// Casts the move of every particle of the step through the physics world, on the job system of the world. Each ray reaches the contact radius past the move, and a particle that hits stops that far from the surface.
void ParticleEmitter2D::collideWithWorld(std::size_t begin) {
    const math::Vec2 origin = getOrigin();
    const std::size_t count = getCount();
    rays.resize(count - begin);
    for (std::size_t index = begin; index < count; ++index) {
        const math::Vec2 from = origin + previousPositions[index - begin];
        const math::Vec2 move = particles.positions[index] - previousPositions[index - begin];
        const bool moving = (particles.flags[index] & (kStuck | kWrapped)) == 0 && !move.isZero();
        const float reach = moving ? getContactRadius(index, std::min(particles.ages[index] / particles.lifetimes[index], 1.0F)) : 0.0F;
        rays.setRay(index - begin, math::Ray2D::between(from, moving ? from + move + move.getNormalized() * reach : from));
    }

    collisionWorld->raycastBatch(rays, {.mask = collisionMask});

    for (std::size_t index = begin; index < count; ++index) {
        if (const std::optional<physics2d::RaycastHit2D>& hit = rays.getHit(index - begin)) {
            const float reach = getContactRadius(index, std::min(particles.ages[index] / particles.lifetimes[index], 1.0F));
            collide(index, hit->hit.point - origin + hit->hit.normal * (reach + 0.01F), hit->hit.normal);
        }
    }
}

void ParticleEmitter2D::runHitTriggers(std::size_t begin) {
    if (!usesHits) {
        return;
    }

    for (std::size_t sub = 0; sub < config.subEmitters.size(); ++sub) {
        if (config.subEmitters[sub].trigger != EmitterConfig2D::SubEmitter::Trigger::Collision) {
            continue;
        }

        for (std::size_t index = begin; index < getCount(); ++index) {
            if ((particles.flags[index] & kHit) != 0) {
                trigger(sub, index, 0.0F);
            }
        }
    }
}

// The firings of a step spread over it along the way each particle went, so a fast particle leaves a stream instead of a clump every frame. A child holds at most its own particles, so the firings of a step never go beyond them.
void ParticleEmitter2D::runAliveTriggers(float deltaSeconds) {
    for (std::size_t sub = 0; sub < config.subEmitters.size(); ++sub) {
        const EmitterConfig2D::SubEmitter& entry = config.subEmitters[sub];
        if (entry.trigger != EmitterConfig2D::SubEmitter::Trigger::Alive) {
            continue;
        }

        const std::size_t capacity = children[sub]->config.maxParticles;
        for (std::size_t index = 0; index < getCount(); ++index) {
            const double due = static_cast<double>(entry.rate) * deltaSeconds + random.nextFloat();
            const std::size_t times = due < static_cast<double>(capacity) ? static_cast<std::size_t>(due) : capacity;
            for (std::size_t repeat = 0; repeat < times; ++repeat) {
                trigger(sub, index, deltaSeconds * static_cast<float>(times - 1 - repeat) / static_cast<float>(times));
            }
        }
    }
}

// Fires the death sub-emitters, then compacts the arrays in place, which keeps the order particles draw in.
void ParticleEmitter2D::removeExpired() {
    for (std::size_t sub = 0; sub < config.subEmitters.size(); ++sub) {
        if (config.subEmitters[sub].trigger == EmitterConfig2D::SubEmitter::Trigger::Death) {
            for (std::size_t index = 0; index < getCount(); ++index) {
                if (particles.ages[index] >= particles.lifetimes[index]) {
                    trigger(sub, index, 0.0F);
                }
            }
        }
    }

    const std::size_t length = config.trail.length;
    std::size_t kept = 0;
    for (std::size_t index = 0; index < particles.ages.size(); ++index) {
        if (particles.ages[index] >= particles.lifetimes[index]) {
            continue;
        }

        if (kept != index) {
            // clang-format off
            particles.forEachArray([kept, index](auto& values) {
                if (!values.empty()) {
                    values[kept] = values[index];
                }
            });
            // clang-format on
            std::copy_n(particles.trails.begin() + static_cast<std::ptrdiff_t>(index * length), length, particles.trails.begin() + static_cast<std::ptrdiff_t>(kept * length));
        }

        ++kept;
    }

    // clang-format off
    particles.forEachArray([kept](auto& values) {
        if (!values.empty()) {
            values.resize(kept);
        }
    });
    // clang-format on
    particles.trails.resize(kept * length);
}

// A frame that lasts longer than the time between two points records the points of the whole time, evenly along the way from the last one.
void ParticleEmitter2D::sampleTrails(float deltaSeconds) {
    const std::size_t length = config.trail.length;
    const std::size_t due = trailClock.advance(deltaSeconds, config.trail.lifetime, length);
    if (due == 0) {
        return;
    }

    for (std::size_t index = 0; index < getCount(); ++index) {
        math::Vec2* block = particles.trails.data() + index * length;
        const math::Vec2 here = particles.positions[index];
        const math::Vec2 last = particles.trailCounts[index] > 0 ? block[0] : here;
        std::memmove(block + due, block, (length - due) * sizeof(math::Vec2));
        for (std::size_t point = 0; point < due; ++point) {
            block[point] = math::Vec2::lerp(here, last, static_cast<float>(point) / static_cast<float>(due));
        }

        particles.trailCounts[index] = static_cast<std::uint16_t>(std::min(particles.trailCounts[index] + due, length));
    }
}

double ParticleEmitter2D::takeBursts() {
    double count = 0.0;
    while (nextBurst < firings.size() && firings[nextBurst].time <= time) {
        const EmitterConfig2D::Burst& planned = config.bursts[firings[nextBurst++].burst];
        if (planned.probability >= 1.0F || random.chance(planned.probability)) {
            count += static_cast<double>(pick(planned.count));
        }
    }

    return count;
}

// Spawns the bursts at the position, then the particles of the rate and of the distance along the segment the emitter moved.
void ParticleEmitter2D::emit(float deltaSeconds) {
    const Emission emission = planEmission(deltaSeconds);
    const math::Vec2 inherited = velocity * config.inheritVelocity;
    spawn(emission.bursts, position, position, inherited, math::Color::white(), 0.0F, 0.0F);
    spawn(emission.spread, previousPosition, position, inherited, math::Color::white(), emission.span, emission.rest);
}

// Follows the emission cycle to the end of the frame, so bursts and the rate keep their pace even when one frame spans several loops. The whole loops inside a long frame count at once with the average count of their bursts.
ParticleEmitter2D::Emission ParticleEmitter2D::planEmission(float deltaSeconds) {
    if (!emitting) {
        emitDebt = 0.0F;
        distanceDebt = 0.0F;
        return {};
    }

    if (!(deltaSeconds > 0.0F)) {
        return {};
    }

    if (delayLeft > 0.0F) {
        delayLeft -= deltaSeconds;
        if (delayLeft > 0.0F) {
            return {};
        }

        deltaSeconds = -delayLeft;
        delayLeft = 0.0F;
    }

    const bool endless = config.cycle == EmitterConfig2D::Cycle::Endless;
    const float duration = config.duration;
    float emitted = deltaSeconds;
    double due = 0.0;

    if (!endless && time >= duration) {
        time = 0.0;
        nextBurst = 0;
    }

    if (endless || deltaSeconds < duration - time) {
        time += deltaSeconds;
        due += takeBursts();
    } else {
        const auto left = static_cast<float>(duration - time);
        time = duration;
        due += takeBursts();
        if (config.cycle == EmitterConfig2D::Cycle::Once) {
            emitting = false;
            emitted = left;
        } else {
            // Every whole loop fires all the bursts, and the last partial loop fires the bursts it reaches.
            const float rest = deltaSeconds - left;
            const float partial = std::fmod(rest, duration);
            double everyBurst = 0.0;
            for (const Firing& firing : firings) {
                const EmitterConfig2D::Burst& planned = config.bursts[firing.burst];
                everyBurst += static_cast<double>(planned.probability) * 0.5 * static_cast<double>(planned.count.min + planned.count.max);
            }

            due += everyBurst * static_cast<double>(std::round((rest - partial) / duration));
            if (partial > 0.0F) {
                time = partial;
                nextBurst = 0;
                due += takeBursts();
            }
        }
    }

    // Fractional particles carry over, so low rates still emit on average at the requested pace.
    emitDebt += config.rate * emitted;
    distanceDebt += math::Vec2::distance(previousPosition, position) * config.rateOverDistance;
    const float whole = std::floor(emitDebt) + std::floor(distanceDebt);
    emitDebt -= std::floor(emitDebt);
    distanceDebt -= std::floor(distanceDebt);
    const auto limit = static_cast<double>(config.maxParticles);
    return {
        .bursts = due < limit ? static_cast<std::size_t>(due) : config.maxParticles,
        .spread = static_cast<double>(whole) < limit ? static_cast<std::size_t>(whole) : config.maxParticles,
        .span = emitted,
        .rest = deltaSeconds - emitted,
    };
}

math::Color ParticleEmitter2D::colorAt(float life) const noexcept {
    const std::vector<math::Color>& colors = config.colors;
    if (config.colorBlend != EmitterConfig2D::ColorBlend::Steps) {
        return Ribbon2D::colorAt(colors, config.colorTimes, life);
    }

    const float progress = math::Math::saturate(life);
    if (config.colorTimes.empty()) {
        return colors[std::min(static_cast<std::size_t>(progress * static_cast<float>(colors.size())), colors.size() - 1)];
    }

    const std::vector<float>& times = config.colorTimes;
    const auto after = std::upper_bound(times.begin(), times.end(), progress);
    return after == times.begin() ? colors.front() : colors[static_cast<std::size_t>(after - times.begin()) - 1];
}

math::Color ParticleEmitter2D::particleColor(std::size_t index) const noexcept {
    const math::Color color = colorAt(particles.ages[index] / particles.lifetimes[index]);
    return particles.tints.empty() ? color : color * particles.tints[index];
}

math::Rect2D ParticleEmitter2D::frameAt(std::size_t index, float life) const noexcept {
    using Mode = EmitterConfig2D::FrameMode;

    if (frames.empty()) {
        return {};
    }

    const std::size_t count = frames.size();
    const auto played = static_cast<std::size_t>(particles.ages[index] * config.frameRate);
    switch (config.frameMode) {
    case Mode::OverLife:
        return frames[std::min(static_cast<std::size_t>(life * static_cast<float>(count)), count - 1)];
    case Mode::Loop:
        return frames[played % count];
    case Mode::LoopRandomStart:
        return frames[(particles.frames[index] + played) % count];
    case Mode::Random:
        return frames[particles.frames[index] % count];
    }

    return frames.front();
}

// The sprite of a particle: its size along the curve, stretched along its motion, turned with its motion and snapped to the steps and the pixel grid.
graphics2d::SpriteInstance2D ParticleEmitter2D::spriteAt(std::size_t index) const noexcept {
    const float life = std::min(particles.ages[index] / particles.lifetimes[index], 1.0F);
    const math::Vec2 heading = particles.velocities[index];

    // Particles keep facing their heading while the speed curve slows them, and stretch with the speed they have.
    float angle = particles.rotations[index];
    if (config.alignToVelocity && !heading.isZero()) {
        angle += heading.getAngle();
    }

    if (config.rotationStep > 0.0F) {
        angle = std::round(angle / config.rotationStep) * config.rotationStep;
    }

    math::Vec2 at = placeOnPlane(getOrigin() + particles.positions[index]);
    if (config.pixelSnap > 0.0F) {
        at = math::Vec2{std::round(at.x / config.pixelSnap), std::round(at.y / config.pixelSnap)} * config.pixelSnap;
    }

    // The motion of an aligned particle turns it to the other side already, so its picture only swaps the sides of the motion.
    const bool turned = (particles.flags[index] & kMirrored) != 0;
    const graphics2d::SpriteFlip2D flip{.horizontal = turned && !config.alignToVelocity, .vertical = turned && config.alignToVelocity};
    return {.position = at, .size = spriteSizeAt(index, life), .source = frameAt(index, life), .rotation = angle, .tilt = config.tilt, .color = particleColor(index), .flip = flip};
}

math::Vec2 ParticleEmitter2D::spriteSizeAt(std::size_t index, float life) const noexcept {
    const float size = sizeAt(index, life);
    const float width = particles.aspects.empty() ? size : size * particles.aspects[index];
    const float stretched = config.stretch > 0.0F ? particles.velocities[index].getLength() * std::fabs(easeDown(config.speedCurve, life)) * config.stretch : 0.0F;
    return {width + stretched, size};
}

float ParticleEmitter2D::sizeAt(std::size_t index, float life) const noexcept {
    const float eased = config.sizeCurve.isLinear() ? life : config.sizeCurve.apply(life);
    return particles.startSizes[index] + (particles.endSizes[index] - particles.startSizes[index]) * eased;
}

float ParticleEmitter2D::getContactRadius(std::size_t index, float life) const noexcept {
    return sizeAt(index, life) * 0.5F * config.collision.sizeScale;
}

bool ParticleEmitter2D::castsRays() const noexcept {
    return config.collision.type == EmitterConfig2D::Collision::Type::World && collisionWorld != nullptr;
}

float ParticleEmitter2D::getSide() const noexcept {
    return mirrored ? -1.0F : 1.0F;
}

math::Vec2 ParticleEmitter2D::mirror(math::Vec2 point) const noexcept {
    return mirrored ? math::Vec2{-point.x, point.y} : point;
}

float ParticleEmitter2D::mirror(float angle) const noexcept {
    return mirrored ? math::Math::kPi - angle : angle;
}

math::Rect2D ParticleEmitter2D::mirror(const math::Rect2D& area) const noexcept {
    return mirrored ? math::Rect2D{-area.getRight(), area.y, area.width, area.height} : area;
}

// Lays a point of the simulation on the tilted plane of the emitter, which passes through the emitter and shortens every height above or below it.
math::Vec2 ParticleEmitter2D::placeOnPlane(math::Vec2 at) const noexcept {
    return {at.x, position.y + (at.y - position.y) * flatten};
}

math::Vec2 ParticleEmitter2D::liftFromPlane(math::Vec2 placed) const noexcept {
    const bool tilted = flatten > 0.0F && flatten < 1.0F;
    return tilted ? math::Vec2{placed.x, position.y + (placed.y - position.y) / flatten} : placed;
}

ParticleEmitter2D::Particle ParticleEmitter2D::getParticle(std::size_t index) const {
    if (gpuParticles) {
        throw std::logic_error("A particle emitter that simulates on the GPU keeps its particles on the GPU, so the CPU reads none of them. Simulate the emitter on the CPU to read its particles.");
    }

    if (index >= getCount()) {
        throw std::out_of_range("The particle emitter has no live particle at that index.");
    }

    return {.position = getOrigin() + particles.positions[index], .velocity = getVelocity(index), .age = particles.ages[index], .lifetime = particles.lifetimes[index], .sprite = spriteAt(index)};
}

// The velocity a particle moves with, which the speed curve scales.
math::Vec2 ParticleEmitter2D::getVelocity(std::size_t index) const noexcept {
    return particles.velocities[index] * easeDown(config.speedCurve, std::min(particles.ages[index] / particles.lifetimes[index], 1.0F));
}

float ParticleEmitter2D::easeDown(const std::optional<math::EasingCurve>& curve, float life) noexcept {
    return curve ? 1.0F - curve->apply(life) : 1.0F;
}

// An emitter draws while it has particles, and one on the GPU until a read of the GPU shows that none lives.
void ParticleEmitter2D::draw(graphics2d::Renderer2D& renderer) const {
    if (gpuParticles) {
        if (gpuParticles->mayHaveParticles()) {
            placeOnGpu();
            gpuParticles->draw(renderer, config);
            drawLights(renderer);
        }
    } else if (getCount() > 0) {
        instances.clear();
        const bool newestFirst = config.particleOrder == EmitterConfig2D::ParticleOrder::NewestFirst;
        for (std::size_t drawn = 0; drawn < getCount(); ++drawn) {
            instances.push_back(spriteAt(newestFirst ? getCount() - 1 - drawn : drawn));
        }

        renderer.drawBatch(config.texture, instances, {.order = config.order});
        drawTrails(renderer);
        drawLights(renderer);
    }

    for (const std::unique_ptr<ParticleEmitter2D>& child : children) {
        child->draw(renderer);
    }
}

// Every sprite reaches at most half its diagonal around its particle, whichever way it turns, and the snap to the pixels moves it by at most one of them.
std::optional<math::Rect2D> ParticleEmitter2D::getDrawnArea() const {
    if (gpuParticles && gpuParticles->mayHaveParticles()) {
        return std::nullopt;
    }

    math::Vec2 low{std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    math::Vec2 high = -low;
    // clang-format off
    const auto cover = [&low, &high](math::Vec2 center, float reach) {
        low = math::Vec2::min(low, center - math::Vec2{reach, reach});
        high = math::Vec2::max(high, center + math::Vec2{reach, reach});
    };
    // clang-format on

    const std::size_t count = particles.positions.size();
    const math::Vec2 origin = getOrigin();
    const EmitterConfig2D::ParticleTrail& trail = config.trail;
    const float ribbonReach = std::max(trail.widthStart, trail.widthEnd) * 0.5F * scale;
    const float lightReach = config.particleLights ? config.particleLights->radius * scale : 0.0F;
    for (std::size_t index = 0; index < count; ++index) {
        const float life = std::min(particles.ages[index] / particles.lifetimes[index], 1.0F);
        const float spriteReach = spriteSizeAt(index, life).getLength() * 0.5F + config.pixelSnap;
        cover(placeOnPlane(origin + particles.positions[index]), std::max({spriteReach, ribbonReach, lightReach}));
        for (std::size_t point = 0; trail.length > 0 && point < particles.trailCounts[index]; ++point) {
            cover(placeOnPlane(origin + particles.trails[index * trail.length + point]), ribbonReach);
        }
    }

    if (config.light) {
        cover(position + mirror(config.light->offset).rotated(rotation) * scale, config.light->radius * scale);
    }

    for (const std::unique_ptr<ParticleEmitter2D>& child : children) {
        const std::optional<math::Rect2D> below = child->getDrawnArea();
        if (!below) {
            return std::nullopt;
        }

        if (!below->isEmpty()) {
            low = math::Vec2::min(low, below->getMin());
            high = math::Vec2::max(high, below->getMax());
        }
    }

    return low.x <= high.x ? math::Rect2D::fromMinMax(low, high) : math::Rect2D{};
}

// The trails of every particle draw as one mesh, from each particle through the points it left behind.
void ParticleEmitter2D::drawTrails(graphics2d::Renderer2D& renderer) const {
    const std::size_t length = config.trail.length;
    if (length == 0) {
        return;
    }

    trailPlaces.resize(length + 1);
    for (std::size_t point = 0; point <= length; ++point) {
        trailPlaces[point] = static_cast<float>(point) / static_cast<float>(length);
    }

    const math::Vec2 origin = getOrigin();
    const EmitterConfig2D::ParticleTrail& trail = config.trail;
    for (std::size_t index = 0; index < getCount(); ++index) {
        const std::size_t points = particles.trailCounts[index];
        if (points == 0) {
            continue;
        }

        trailLine.clear();
        trailLine.push_back(placeOnPlane(origin + particles.positions[index]));
        for (std::size_t point = 0; point < points; ++point) {
            trailLine.push_back(placeOnPlane(origin + particles.trails[index * length + point]));
        }

        ribbon.draw(renderer, trailLine, trailPlaces, {.widthStart = trail.widthStart * scale, .widthEnd = trail.widthEnd * scale, .colors = trail.colors, .tint = particleColor(index)}, trail.texture, config.order);
    }
}

// Lights only exist in lit canvases, so other canvases draw the particles alone.
void ParticleEmitter2D::drawLights(graphics2d::Renderer2D& renderer) const {
    if ((!config.light && !config.particleLights) || !renderer.isCanvasLit()) {
        return;
    }

    if (config.light) {
        const EmitterConfig2D::Light& glow = *config.light;
        float strength = glow.intensity;
        if (glow.flicker.amount > 0.0F) {
            strength *= lighting2d::LightFlicker2D::intensity(clock, glow.flicker.speed, glow.flicker.amount, seed);
        }

        if (glow.fade == EmitterConfig2D::Light::Fade::Cycle && !emitting) {
            strength = 0.0F;
        } else if (glow.fade == EmitterConfig2D::Light::Fade::Count) {
            strength *= peakCount > 0 ? static_cast<float>(getCount()) / static_cast<float>(peakCount) : 0.0F;
        }

        if (strength > 0.0F) {
            renderer.drawLight({.type = glow.type, .position = position + mirror(glow.offset).rotated(rotation) * scale, .radius = glow.radius * scale, .color = glow.color, .intensity = strength});
        }
    }

    if (config.particleLights && config.particleLights->max > 0 && !gpuParticles) {
        const EmitterConfig2D::ParticleLights& lights = *config.particleLights;
        const math::Vec2 origin = getOrigin();
        const std::size_t shown = std::min(lights.max, getCount());
        for (std::size_t light = 0; light < shown; ++light) {
            const std::size_t index = light * getCount() / shown;
            const math::Color color = particleColor(index);
            if (color.a > 0.0F) {
                renderer.drawLight({.position = placeOnPlane(origin + particles.positions[index]), .radius = lights.radius * scale, .color = color.withAlpha(1.0F), .intensity = lights.intensity * color.a});
            }
        }
    }
}

void ParticleEmitter2D::clear() noexcept {
    particles.forEachArray([](auto& values) { values.clear(); });
    particles.trails.clear();
    heldBursts.clear();
    emitDebt = 0.0F;
    distanceDebt = 0.0F;

    if (gpuParticles) {
        gpuParticles->clear(false);
    }

    for (const std::unique_ptr<ParticleEmitter2D>& child : children) {
        child->clear();
    }

    liveParticles.set(0);
    ++changes;
}

} // namespace haylen::particles2d
