#include "3d/particles/EmitterSimulation3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "3d/particles/EmitterCheck3D.hpp"
#include "3d/particles/ParticleLook3D.hpp"
#include "3d/particles/SpawnShape3D.hpp"
#include "haylen/3d/graphics/Copies3D.hpp"
#include "haylen/audio/Emitter.hpp"
#include "haylen/audio/MixerValues.hpp"
#include "haylen/audio/SoundObject.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/math/Math.hpp"
#include "math/NoiseHelper.hpp"
#include "particles/EmitterKeys.hpp"
#include "particles/ModuleOptions.hpp"

namespace haylen::particles3d {

debug::ObjectCounter& EmitterSimulation3D::emitterCounter = *new debug::ObjectCounter("ParticleEmitter3D", debug::ObjectCounter::Kind::Native);
debug::ObjectCounter& EmitterSimulation3D::particleCounter = *new debug::ObjectCounter("Particle3D", debug::ObjectCounter::Kind::Native);

EmitterSimulation3D::EmitterSimulation3D(EmitterConfig3D settings, std::uint64_t seedValue, std::shared_ptr<GpuSimulation3D> sharedSimulation) : gpuSimulation(std::move(sharedSimulation)), seed(seedValue), random(seedValue), noise(seedValue) {
    check(settings);
    take(std::move(settings));
    prepare();
    restart();
}

void EmitterSimulation3D::check(const EmitterConfig3D& settings) const {
    EmitterCheck3D::check(settings);
    if (settings.simulation == EmitterConfig3D::Simulation::Cpu) {
        return;
    }

    if (!gpuSimulation) {
        throw std::invalid_argument("A particle emitter that asks for the simulation \"gpu\" needs the GPU simulation of the 3D particles plugin, which the emitters that the particles module makes take.");
    }
}

void EmitterSimulation3D::take(EmitterConfig3D settings) {
    config = std::move(settings);
    if (config.simulation == EmitterConfig3D::Simulation::Cpu) {
        return;
    }

    gpuSimulation->noteCpuSimulation();
    if (const std::size_t most = gpuSimulation->getMaxParticles(); config.maxParticles > most) {
        gpuSimulation->noteFewerParticles(config.maxParticles);
        config.maxParticles = most;
    }
}

bool EmitterSimulation3D::playsSounds(const EmitterConfig3D& settings) {
    using Action = EmitterConfig3D::Observer::Action;
    // clang-format off
    const bool observes = std::ranges::any_of(settings.observers, [](const EmitterConfig3D::Observer& observer) {
        return observer.action == Action::Sound || (observer.action == Action::Emit && observer.emission.config && playsSounds(*observer.emission.config));
    });
    // clang-format on
    return observes || std::ranges::any_of(settings.subEmitters, [](const EmitterConfig3D::SubEmitter& sub) { return sub.config && playsSounds(*sub.config); });
}

void EmitterSimulation3D::setConfig(EmitterConfig3D value) {
    check(value);
    take(std::move(value));
    prepare();
    resetForces();
    forgetChanges();
}

void EmitterSimulation3D::forgetChanges() noexcept {
    for (std::size_t watching = 0; watching < config.observers.size(); ++watching) {
        if (config.observers[watching].action == EmitterConfig3D::Observer::Action::Change) {
            heldByEmitter &= ~(1U << watching);
        }
    }
}

void EmitterSimulation3D::prepare() {
    ParticleLook3D::cutFrames(config, frames);
    clock.configure(config);
    prepareChildren();
    if (config.simulation == EmitterConfig3D::Simulation::Gpu && !gpuSimulation->getRefusal()) {
        prepareGpu();
    } else {
        gpu.reset();
        prepareStore();
    }

    soundsPlayed.assign(config.observers.size(), 0);
    place.local = config.localSpace;
    ++lookRevision;
    ++revision;
}

// The particles of the GPU replace the arrays of the CPU, which hold nothing meanwhile.
void EmitterSimulation3D::prepareGpu() {
    if (gpu) {
        gpu->configure();
        return;
    }

    store = {};
    moduleViews = {};
    gpu = std::make_unique<GpuEmitter3D>(*gpuSimulation, config, frames, seed);
    gpu->setCollisionHeights(collisionHeights);
    gpu->setCollisionField(collisionField);
    gpu->setVectorField(vectorField);
}

void EmitterSimulation3D::prepareStore() {
    using Mode = EmitterConfig3D::FrameMode;
    using Condition = EmitterConfig3D::Observer::Condition;
    // clang-format off
    const bool holds = std::ranges::any_of(config.observers, [](const EmitterConfig3D::Observer& observer) {
        return observer.condition == Condition::Age || observer.condition == Condition::Speed || observer.condition == Condition::Distance;
    });
    // clang-format on
    const ParticleStore3D::Features features{
        .tints = !config.tints.empty() || inheritsColor || !config.modules.empty(),
        .aspects = config.aspect.min != 1.0F || config.aspect.max != 1.0F,
        .frames = config.frameMode == Mode::LoopRandomStart || config.frameMode == Mode::Random,
        .flags = config.collision.type != EmitterConfig3D::Collision::Type::None,
        .axes = config.mesh.isValid() && config.facing != EmitterConfig3D::Facing::Velocity,
        .held = holds,
        .trailLength = config.trail.length,
    };
    store.configure(features, config.maxParticles);
    prepareModuleViews();
}

void EmitterSimulation3D::resetForces() noexcept {
    rate = config.rate;
    forces = {.gravity = config.gravity, .damping = config.damping, .turbulence = config.turbulence};
}

// The children that keep their effect keep their live particles.
void EmitterSimulation3D::prepareChildren() {
    std::vector<ChildSource> sources;
    for (const EmitterConfig3D::SubEmitter& sub : config.subEmitters) {
        sources.push_back({.config = sub.config, .inheritsColor = sub.inheritColor, .simulation = config.simulation});
    }

    observerChildren.assign(config.observers.size(), 0);
    for (std::size_t index = 0; index < config.observers.size(); ++index) {
        const EmitterConfig3D::Observer& observer = config.observers[index];
        if (observer.action == EmitterConfig3D::Observer::Action::Emit) {
            observerChildren[index] = sources.size();
            sources.push_back({.config = observer.emission.config, .inheritsColor = observer.emission.inheritColor, .simulation = config.simulation});
        }
    }

    std::vector<std::shared_ptr<EmitterSimulation3D>> kept(sources.size());
    for (std::size_t index = 0; index < sources.size(); ++index) {
        if (index < childSources.size() && childSources[index] == sources[index]) {
            kept[index] = std::move(children[index]);
            continue;
        }

        // A child spawns only where its parent tells it to, in the world.
        EmitterConfig3D child = *sources[index].config;
        child.simulation = sources[index].simulation;
        child.localSpace = false;
        child.prewarm = 0.0F;
        child.delay = 0.0F;
        child.light.reset();
        auto made = std::make_shared<EmitterSimulation3D>(std::move(child), seed * 31U + index + 1U, gpuSimulation);
        made->emitting = false;
        made->inheritsColor = sources[index].inheritsColor;
        made->prepare();
        made->setCollisionWorld(collisionWorld, collisionMask);
        made->setCollisionHeights(collisionHeights);
        made->setCollisionField(collisionField);
        made->setVectorField(vectorField);
        kept[index] = std::move(made);
    }

    children = std::move(kept);
    childSources = std::move(sources);
}

void EmitterSimulation3D::placeChildren() {
    for (const std::shared_ptr<EmitterSimulation3D>& child : children) {
        child->place = place;
        child->place.local = false;
        child->placeChildren();
    }
}

// The arrays reserve their memory for `maxParticles` and never grow past it, so the views stay over their memory until the next configuration.
void EmitterSimulation3D::prepareModuleViews() {
    if (config.modules.empty()) {
        moduleViews = {};
        return;
    }

    const std::size_t capacity = std::max(config.maxParticles, store.positions.size());
    moduleViews[0] = varn::dataview::DataView::wrap(store.positions.data(), capacity * sizeof(math::Vec3), {});
    moduleViews[1] = varn::dataview::DataView::wrap(store.velocities.data(), capacity * sizeof(math::Vec3), {});
    moduleViews[2] = varn::dataview::DataView::wrap(store.ages.data(), capacity * sizeof(float), {});
    moduleViews[3] = varn::dataview::DataView::wrap(store.lifetimes.data(), capacity * sizeof(float), {});
    moduleViews[4] = varn::dataview::DataView::wrap(store.rotations.data(), capacity * sizeof(float), {});
    moduleViews[5] = varn::dataview::DataView::wrap(store.spins.data(), capacity * sizeof(float), {});
    moduleViews[6] = varn::dataview::DataView::wrap(store.startSizes.data(), capacity * sizeof(float), {});
    moduleViews[7] = varn::dataview::DataView::wrap(store.endSizes.data(), capacity * sizeof(float), {});
    moduleViews[8] = varn::dataview::DataView::wrap(store.tints.data(), capacity * sizeof(math::Color), {});

    moduleOptions.clear();
    for (const EmitterConfig3D::Module& module : config.modules) {
        moduleOptions.push_back(haylen::particles::ModuleOptions::resolve(module));
    }

    if (moduleKey == 0) {
        moduleKey = haylen::particles::EmitterKeys::next();
    }
}

void EmitterSimulation3D::setAttractor(std::size_t index, math::Vec3 value) {
    if (index >= config.attractors.size()) {
        throw std::out_of_range("The particle emitter has no attractor at that index.");
    }

    if (!value.isFinite()) {
        throw std::invalid_argument("The position of a particle attractor must be finite.");
    }

    config.attractors[index].position = value;
    if (gpu) {
        gpu->followAttractors();
    }
}

void EmitterSimulation3D::setCollisionWorld(const std::shared_ptr<physics3d::PhysicsWorld3D>& world, std::uint32_t mask) {
    collisionWorld = world;
    collisionMask = mask;
    motion.setCollisionWorld(world, mask);
    for (const std::shared_ptr<EmitterSimulation3D>& child : children) {
        child->setCollisionWorld(world, mask);
    }
}

void EmitterSimulation3D::setCollisionHeights(const std::shared_ptr<const HeightField3D>& heights) {
    collisionHeights = heights;
    motion.setCollisionHeights(heights);
    if (gpu) {
        gpu->setCollisionHeights(heights);
    }

    for (const std::shared_ptr<EmitterSimulation3D>& child : children) {
        child->setCollisionHeights(heights);
    }
}

void EmitterSimulation3D::setCollisionField(const PlacedDistanceField3D& field) {
    if (!field.position.isFinite()) {
        throw std::invalid_argument("The position of the distance field that particles collide with must be finite.");
    }

    collisionField = field;
    placeFields();
    for (const std::shared_ptr<EmitterSimulation3D>& child : children) {
        child->setCollisionField(field);
    }
}

void EmitterSimulation3D::setVectorField(const PlacedVectorField3D& field) {
    if (!field.position.isFinite() || !std::isfinite(field.strength) || !std::isfinite(field.grip) || field.grip < 0.0F) {
        throw std::invalid_argument("The vector field of a particle emitter takes a finite position and strength, and a grip that is finite and not below 0.");
    }

    vectorField = field;
    placeFields();
    for (const std::shared_ptr<EmitterSimulation3D>& child : children) {
        child->setVectorField(field);
    }
}

void EmitterSimulation3D::placeFields() {
    motion.setCollisionField(collisionField);
    motion.setVectorField(vectorField);
    if (gpu) {
        gpu->setCollisionField(collisionField);
        gpu->setVectorField(vectorField);
    }
}

void EmitterSimulation3D::shiftOrigin(const math::DVec3& offset) {
    place.position = offset.rebase(place.position);
    previousPosition = offset.rebase(previousPosition);
    for (HeldBurst& held : heldBursts) {
        held.position = offset.rebase(held.position);
    }

    bool attracts = false;
    for (EmitterConfig3D::Attractor& attractor : config.attractors) {
        if (attractor.space == EmitterConfig3D::Attractor::Space::World) {
            attractor.position = offset.rebase(attractor.position);
            attracts = true;
        }
    }

    collisionField.position = offset.rebase(collisionField.position);
    if (vectorField.space == PlacedVectorField3D::Space::World) {
        vectorField.position = offset.rebase(vectorField.position);
    }

    placeFields();
    if (gpu) {
        gpu->shiftOrigin(offset);
        if (attracts) {
            gpu->followAttractors();
        }
    } else if (!place.local) {
        store.shiftOrigin(offset);
    }

    for (const std::shared_ptr<EmitterSimulation3D>& child : children) {
        child->shiftOrigin(offset);
    }

    ++revision;
}

void EmitterSimulation3D::clear() noexcept {
    store.clear();
    if (gpu) {
        gpu->clear(false);
    }

    heldBursts.clear();
    clock.clearDebts();
    for (const std::shared_ptr<EmitterSimulation3D>& child : children) {
        child->clear();
    }

    liveParticles.set(0);
    ++revision;
}

void EmitterSimulation3D::restart() {
    clear();
    if (gpu) {
        gpu->clear(true);
    }

    clock.restart(config);
    resetForces();
    heldByEmitter = 0;
    seconds = 0.0;
    trailClock.restart();
    spawned = 0;
    peakCount = 0;
    prewarmed = false;
    emitting = true;
}

bool EmitterSimulation3D::isAlive() const noexcept {
    return emitting || hasParticles() || !heldBursts.empty() || std::ranges::any_of(children, [](const std::shared_ptr<EmitterSimulation3D>& child) { return child->isAlive(); });
}

float EmitterSimulation3D::getLightStrength() const {
    using Fade = EmitterConfig3D::Light::Fade;
    const EmitterConfig3D::Light& light = *config.light;
    float strength = 1.0F;
    if (light.flicker.amount > 0.0F) {
        // Layered noise wavers like a flame, and the seed gives each emitter a flame of its own.
        static constexpr math::Noise3D::FractalOptions kFlame{.octaves = 3};
        const auto way = static_cast<float>(math::NoiseHelper::wrapSimplex3D(seconds * light.flicker.speed));
        const float wave = noise.fractal(math::Vec3{way, 0.0F, 0.0F}, kFlame);
        strength = 1.0F - light.flicker.amount * std::clamp(0.5F + 0.5F * wave, 0.0F, 1.0F);
    }

    if (light.fade == Fade::Cycle && !emitting) {
        return 0.0F;
    }

    if (light.fade == Fade::Count) {
        strength *= peakCount > 0 ? static_cast<float>(getCount()) / static_cast<float>(peakCount) : 0.0F;
    }

    return strength;
}

// The children simulate where their parent does, and every one is asked, so the programs of all of them compile side by side.
bool EmitterSimulation3D::isWaiting() {
    if (!gpu) {
        return false;
    }

    bool waiting = !gpu->isReady();
    for (const std::shared_ptr<EmitterSimulation3D>& child : children) {
        waiting = child->isWaiting() || waiting;
    }

    return waiting;
}

void EmitterSimulation3D::hold(float deltaSeconds) {
    placeChildren();
    for (const std::shared_ptr<EmitterSimulation3D>& child : children) {
        child->hold(deltaSeconds);
    }

    measureVelocity(deltaSeconds);
    previousPosition = place.position;
}

void EmitterSimulation3D::carry() {
    placeChildren();
    moveParticles(math::DVec3::fromVec3(previousPosition) - math::DVec3::fromVec3(place.position));
    hold(0.0F);
}

// Particles in the space of the emitter come along with it already.
void EmitterSimulation3D::moveParticles(const math::DVec3& offset) {
    if (offset.isZero()) {
        return;
    }

    if (gpu) {
        gpu->shiftOrigin(offset);
    } else if (!place.local) {
        store.shiftOrigin(offset);
    }

    ++revision;
    for (const std::shared_ptr<EmitterSimulation3D>& child : children) {
        child->moveParticles(offset);
    }
}

float EmitterSimulation3D::getSettleSeconds() const noexcept {
    float below = 0.0F;
    for (const std::shared_ptr<EmitterSimulation3D>& child : children) {
        below = std::max(below, child->getSettleSeconds());
    }

    return clock.getCycleSeconds(config) + config.lifetime.max + (config.trail.length > 0 ? config.trail.lifetime : 0.0F) + below;
}

// The bounds, the walls and the floor of the emitter turn with it, while the world around it stands still.
bool EmitterSimulation3D::isSameTurned() const noexcept {
    using Shape = EmitterConfig3D::Shape;
    using Collision = EmitterConfig3D::Collision::Type;
    using Direction = EmitterConfig3D::DirectionMode;
    const bool round = config.shape == Shape::Point || config.shape == Shape::Sphere;
    const bool everywhere = config.spread >= math::Math::kPi * 2.0F || config.directionMode == Direction::Outward || config.directionMode == Direction::Inward;
    const bool open = !config.bounds && config.collision.type != Collision::Bounds && config.collision.type != Collision::Floor;
    const bool even = config.tangentialAcceleration.min == 0.0F && config.tangentialAcceleration.max == 0.0F && (!config.light || config.light->offset.isZero()) && config.modules.empty();

    // clang-format off
    return round && everywhere && open && even
        && std::ranges::none_of(config.attractors, [](const EmitterConfig3D::Attractor& attractor) { return attractor.space == EmitterConfig3D::Attractor::Space::Emitter && !attractor.position.isZero(); })
        && std::ranges::all_of(children, [](const std::shared_ptr<EmitterSimulation3D>& child) { return child->isSameTurned(); });
    // clang-format on
}

std::optional<math::Box3D> EmitterSimulation3D::getShownBox() const {
    std::optional<math::Box3D> box;
    const auto cover = [&box](const math::Box3D& other) { box = box ? box->merged(other) : other; };
    if (gpu) {
        if (gpu->mayHaveParticles()) {
            cover(gpu->getBounds(place));
        }
    } else {
        const float ribbon = std::max(config.trail.widthStart, config.trail.widthEnd) * 0.5F * place.scale;
        const float light = config.particleLights ? config.particleLights->radius * place.scale : 0.0F;
        const std::size_t length = store.features.trailLength;
        for (std::size_t index = 0; index < store.size(); ++index) {
            const float reach = std::max({ParticleLook3D::getExtent(config, store, index).getLength() * 0.5F, ribbon, light});
            cover(math::Box3D::fromCenter(place.toWorld(store.positions[index]), math::Vec3{reach, reach, reach} * 2.0F));
            for (std::size_t point = 0; length > 0 && point < store.trailCounts[index]; ++point) {
                cover(math::Box3D::fromCenter(place.toWorld(store.trails[index * length + point]), math::Vec3{ribbon, ribbon, ribbon} * 2.0F));
            }
        }
    }

    if (config.light && hasParticles()) {
        const float reach = config.light->radius * place.scale;
        cover(math::Box3D::fromCenter(place.position + place.getRotation().rotate(config.light->offset) * place.scale, math::Vec3{reach, reach, reach} * 2.0F));
    }

    for (const std::shared_ptr<EmitterSimulation3D>& child : children) {
        if (const std::optional<math::Box3D> below = child->getShownBox()) {
            cover(*below);
        }
    }

    return box;
}

void EmitterSimulation3D::measureVelocity(float deltaSeconds) noexcept {
    velocity = deltaSeconds > 0.0F ? (place.position - previousPosition) / deltaSeconds : math::Vec3{};
}

// The bursts that the emitter held come before the time that starts to run, as they came before it.
void EmitterSimulation3D::update(float deltaSeconds, core::JobSystem* jobs, Sink& sink) {
    motion.requireSurfaces();
    placeChildren();
    for (const HeldBurst& held : heldBursts) {
        runBurst(held);
    }

    heldBursts.clear();
    prewarm();
    step(deltaSeconds, jobs, &sink);
}

void EmitterSimulation3D::prewarm() {
    for (const std::shared_ptr<EmitterSimulation3D>& child : children) {
        child->prewarm();
    }

    if (prewarmed) {
        return;
    }

    prewarmed = true;
    previousPosition = place.position;
    const float stride = gpu ? std::max(kPrewarmStep, config.prewarm / kMaxGpuPrewarmSteps) : kPrewarmStep;
    for (float elapsed = 0.0F; elapsed < config.prewarm; elapsed += stride) {
        step(std::min(stride, config.prewarm - elapsed), nullptr, nullptr);
    }
}

void EmitterSimulation3D::step(float deltaSeconds, core::JobSystem* jobs, Sink* sink) {
    // The children move first, so the particles that this step spawns in them start at the moment of the step that spawned them.
    for (const std::shared_ptr<EmitterSimulation3D>& child : children) {
        child->step(deltaSeconds, jobs, sink);
    }

    measureVelocity(deltaSeconds);
    seconds += deltaSeconds;
    std::ranges::fill(soundsPlayed, std::size_t{0});
    motion.requireSurfaces();
    if (gpu) {
        stepOnGpu(deltaSeconds);
    } else {
        stepOnCpu(deltaSeconds, jobs, sink);
    }

    previousPosition = place.position;
    peakCount = std::max(peakCount, getCount());
    observeEmitter(sink);
    liveParticles.set(getCount());
    ++revision;
}

void EmitterSimulation3D::stepOnCpu(float deltaSeconds, core::JobSystem* jobs, Sink* sink) {
    motion.prepare(forces, seconds);
    const bool casts = motion.castsRays();
    if (casts) {
        motion.noteStarts();
    }

    if (jobs == nullptr) {
        motion.move(deltaSeconds, 0, store.size());
    } else {
        // clang-format off
        jobs->parallelFor(0, store.size(), kParallelGrain, [this, deltaSeconds](std::size_t begin, std::size_t end) {
            motion.move(deltaSeconds, begin, end);
        });
        // clang-format on
    }

    if (casts) {
        motion.collideWithWorld(0);
    }

    runModules(deltaSeconds);
    runHitTriggers(0);
    runAliveTriggers(deltaSeconds);
    observeParticles(0, sink);
    runDeathTriggers();
    store.removeExpired();

    const std::size_t firstBorn = store.size();
    emit(deltaSeconds);
    observeParticles(firstBorn, sink);
    sampleTrails(deltaSeconds);
}

GpuEmitter3D::Moment EmitterSimulation3D::getMoment() {
    return {.place = place, .forces = forces, .clock = seconds, .cycle = clock.getProgress(config), .seed = static_cast<std::uint32_t>(random.nextU64())};
}

void EmitterSimulation3D::stepOnGpu(float deltaSeconds) {
    std::ranges::for_each(config.modules, EmitterCheck3D::requireModule);
    const float distance = math::Vec3::distance(previousPosition, place.position);
    const EmissionClock3D::Emission emission = clock.plan(config, deltaSeconds, distance, rate, emitting, random);
    const math::Vec3 inherited = velocity * config.inheritVelocity;
    const std::array<GpuEmitter3D::Request, 2> requests{{
        {.count = emission.bursts, .from = place.position, .to = place.position, .inherited = inherited},
        {.count = emission.spread, .from = previousPosition, .to = place.position, .inherited = inherited, .span = emission.span, .rest = emission.rest},
    }};
    gpu->step(deltaSeconds, requests, getMoment());
    sampleTrails(deltaSeconds);
    spawnChildrenOnGpu();
}

// An emitter without a particle dispatched nothing, so its records are those of an earlier step.
void EmitterSimulation3D::spawnChildrenOnGpu() {
    if (!gpu->mayHaveParticles()) {
        return;
    }

    for (std::size_t sub = 0; sub < config.subEmitters.size(); ++sub) {
        EmitterSimulation3D& child = *children[sub];
        child.gpu->spawnFrom(*gpu, sub, child.getMoment());
        child.spawnChildrenOnGpu();
    }
}

void EmitterSimulation3D::runModules(float deltaSeconds) {
    if (config.modules.empty()) {
        return;
    }

    Module3DClient::Step moduleStep{
        .deltaSeconds = deltaSeconds,
        .count = static_cast<std::uint32_t>(store.size()),
        .center = place.getCenter(),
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
        const EmitterConfig3D::Module& module = config.modules[index];
        EmitterCheck3D::requireModule(module);
        moduleStep.options = moduleOptions[index];
        module.client.update(moduleStep);
    }
}

float EmitterSimulation3D::pick(math::FloatRange range) {
    return range.min == range.max ? range.min : random.range(range.min, range.max);
}

math::Color EmitterSimulation3D::pickTint() {
    const std::vector<math::Color>& tints = config.tints;
    if (tints.empty()) {
        return math::Color::white();
    }

    switch (config.tintMode) {
    case EmitterConfig3D::TintMode::Random:
        return tints[static_cast<std::size_t>(random.nextU64() % tints.size())];
    case EmitterConfig3D::TintMode::Cycle:
        return tints[spawned % tints.size()];
    case EmitterConfig3D::TintMode::CycleTime:
        break;
    }

    const float share = clock.getProgress(config) * static_cast<float>(tints.size());
    return tints[std::min(static_cast<std::size_t>(share), tints.size() - 1)];
}

bool EmitterSimulation3D::spawnParticle(math::Vec3 origin, const Birth& birth) {
    const SpawnShape3D::Place born = SpawnShape3D::pick(config, random);
    const float scale = place.scale;
    const math::Vec3 offset = born.offset * scale;
    const math::Vec3 position = place.local ? offset : origin + place.getRotation().rotate(offset);
    const math::Vec3 leaving = place.fromEmitterDirection(born.direction) * (pick(config.speed) * scale) + place.fromWorldDirection(birth.inherited);
    if (!position.isFinite() || !leaving.isFinite()) {
        return false;
    }

    const float startSize = pick(config.startSize) * scale;
    store.positions.push_back(position);
    store.velocities.push_back(leaving);
    store.ages.push_back(0.0F);
    store.lifetimes.push_back(pick(config.lifetime));
    store.startSizes.push_back(startSize);
    store.endSizes.push_back(config.endSizeScale ? startSize * pick(*config.endSizeScale) : pick(config.endSize) * scale);
    store.rotations.push_back(pick(config.rotation));
    store.spins.push_back(pick(config.spin));
    store.radial.push_back(pick(config.radialAcceleration) * scale);
    store.tangential.push_back(pick(config.tangentialAcceleration) * scale);
    const ParticleStore3D::Features& features = store.features;
    if (features.tints) {
        store.tints.push_back(pickTint() * birth.tint);
    }

    if (features.aspects) {
        store.aspects.push_back(pick(config.aspect));
    }

    if (features.frames) {
        store.frames.push_back(frames.empty() ? 0U : static_cast<std::uint32_t>(random.nextU64() % frames.size()));
    }

    if (features.flags) {
        store.flags.push_back(0);
    }

    if (features.axes) {
        store.axes.push_back(config.rotationAxis ? place.fromEmitterDirection(config.rotationAxis->getNormalized()) : random.onSphere());
    }

    if (features.held) {
        store.held.push_back(0);
    }

    if (features.trailLength > 0) {
        store.trailCounts.push_back(0);
        store.trails.resize(store.trails.size() + features.trailLength);
    }

    ++spawned;
    return true;
}

// World collision casts each new particle from where it was born, over the seconds it lived since then. A particle that already hit a surface on that way fires the sub-emitters of its hit, since its next step forgets the hit.
void EmitterSimulation3D::spawn(std::size_t count, const Birth& birth) {
    if (gpu) {
        if (count > 0) {
            gpu->burst({.count = count, .from = birth.from, .to = birth.to, .inherited = birth.inherited, .tint = birth.tint, .span = birth.span, .rest = birth.rest}, getMoment());
            spawnChildrenOnGpu();
        }

        return;
    }

    const std::size_t room = config.maxParticles - std::min(store.size(), config.maxParticles);
    const std::size_t made = std::min(count, room);
    const std::size_t firstBorn = store.size();
    const bool moves = birth.span + birth.rest > 0.0F;
    const bool casts = moves && motion.castsRays();
    motion.clearStarts();
    for (std::size_t index = 0; index < made; ++index) {
        const float share = static_cast<float>(index + 1) / static_cast<float>(made);
        if (!spawnParticle(math::Vec3::lerp(birth.from, birth.to, share), birth)) {
            continue;
        }

        const std::size_t born = store.size() - 1;
        if (casts) {
            motion.noteStart(store.positions[born]);
        }

        const float lived = birth.rest + birth.span * (1.0F - share);
        if (lived > 0.0F) {
            motion.move(lived, born, born + 1);
        }

        for (std::size_t sub = 0; sub < config.subEmitters.size(); ++sub) {
            if (config.subEmitters[sub].trigger == EmitterConfig3D::SubEmitter::Trigger::Birth) {
                trigger(sub, born, lived);
            }
        }
    }

    if (casts) {
        motion.collideWithWorld(firstBorn);
    }

    if (moves) {
        runHitTriggers(firstBorn);
    }
}

void EmitterSimulation3D::burst(std::size_t count) {
    const HeldBurst asked{.count = count, .position = place.position, .velocity = velocity};
    if (count > 0 && isWaiting()) {
        heldBursts.push_back(asked);
        return;
    }

    placeChildren();
    runBurst(asked);
}

// A burst spawns where it was asked for, while the particles of a local space emitter follow it.
void EmitterSimulation3D::runBurst(const HeldBurst& asked) {
    const math::Vec3 at = place.local ? place.position : asked.position;
    spawn(asked.count, {.from = at, .to = at, .inherited = asked.velocity * config.inheritVelocity});
    liveParticles.set(getCount());
    ++revision;
}

// Spawns the bursts at the position, then the particles of the rate and of the distance along the way the emitter moved.
void EmitterSimulation3D::emit(float deltaSeconds) {
    const float distance = math::Vec3::distance(previousPosition, place.position);
    const EmissionClock3D::Emission emission = clock.plan(config, deltaSeconds, distance, rate, emitting, random);
    const math::Vec3 inherited = velocity * config.inheritVelocity;
    spawn(emission.bursts, {.from = place.position, .to = place.position, .inherited = inherited});
    spawn(emission.spread, {.from = previousPosition, .to = place.position, .inherited = inherited, .span = emission.span, .rest = emission.rest});
}

ParticleEmitter3D::Particle EmitterSimulation3D::describe(std::size_t index) const noexcept {
    return {
        .position = place.toWorld(store.positions[index]),
        .velocity = place.toWorldDirection(ParticleLook3D::getVelocity(config, store, index)),
        .age = store.ages[index],
        .lifetime = store.lifetimes[index],
        .size = ParticleLook3D::getExtent(config, store, index),
        .rotation = ParticleLook3D::getRotation(config, store, index),
        .color = ParticleLook3D::getColor(config, store, index),
    };
}

// Spawns the particles of a sub-emitter where a particle of this emitter was `lived` seconds ago, with the velocity and the color it passes on, and they move for that time.
void EmitterSimulation3D::trigger(std::size_t subEmitter, std::size_t index, float lived) {
    const EmitterConfig3D::SubEmitter& sub = config.subEmitters[subEmitter];
    if (sub.probability < 1.0F && !random.chance(sub.probability)) {
        return;
    }

    const std::size_t count = EmissionClock3D::pick(sub.count, random);
    const ParticleEmitter3D::Particle source = describe(index);
    const math::Vec3 at = source.position - source.velocity * lived;
    children[subEmitter]->spawn(count, {.from = at, .to = at, .inherited = source.velocity * sub.inheritVelocity, .tint = sub.inheritColor ? source.color : math::Color::white(), .rest = lived});
}

void EmitterSimulation3D::runHitTriggers(std::size_t begin) {
    if (store.flags.empty()) {
        return;
    }

    for (std::size_t sub = 0; sub < config.subEmitters.size(); ++sub) {
        if (config.subEmitters[sub].trigger != EmitterConfig3D::SubEmitter::Trigger::Collision) {
            continue;
        }

        for (std::size_t index = begin; index < store.size(); ++index) {
            if ((store.flags[index] & ParticleStore3D::kHit) != 0) {
                trigger(sub, index, 0.0F);
            }
        }
    }
}

// The firings of a step spread over it along the way each particle went, so a fast particle leaves a stream instead of a clump every frame. A child holds at most its own particles, so the firings of a step never go beyond them.
void EmitterSimulation3D::runAliveTriggers(float deltaSeconds) {
    for (std::size_t sub = 0; sub < config.subEmitters.size(); ++sub) {
        const EmitterConfig3D::SubEmitter& entry = config.subEmitters[sub];
        if (entry.trigger != EmitterConfig3D::SubEmitter::Trigger::Alive) {
            continue;
        }

        const std::size_t capacity = children[sub]->config.maxParticles;
        for (std::size_t index = 0; index < store.size(); ++index) {
            const double due = static_cast<double>(entry.rate) * deltaSeconds + random.nextFloat();
            const std::size_t times = due < static_cast<double>(capacity) ? static_cast<std::size_t>(due) : capacity;
            for (std::size_t repeat = 0; repeat < times; ++repeat) {
                trigger(sub, index, deltaSeconds * static_cast<float>(times - 1 - repeat) / static_cast<float>(times));
            }
        }
    }
}

void EmitterSimulation3D::runDeathTriggers() {
    for (std::size_t sub = 0; sub < config.subEmitters.size(); ++sub) {
        if (config.subEmitters[sub].trigger != EmitterConfig3D::SubEmitter::Trigger::Death) {
            continue;
        }

        for (std::size_t index = 0; index < store.size(); ++index) {
            if (store.isExpired(index)) {
                trigger(sub, index, 0.0F);
            }
        }
    }
}

// A step that lasts longer than the time between two points records the points of the whole time, evenly along the way from the last one.
void EmitterSimulation3D::sampleTrails(float deltaSeconds) {
    const std::size_t due = trailClock.advance(deltaSeconds, config.trail.lifetime, config.trail.length);
    if (due == 0) {
        return;
    }

    if (gpu) {
        gpu->sampleTrails(due);
    } else {
        store.sampleTrails(due);
    }
}

float EmitterSimulation3D::getObserved(EmitterConfig3D::Observer::Condition condition, std::size_t index) const noexcept {
    using Condition = EmitterConfig3D::Observer::Condition;
    if (condition == Condition::Age) {
        return store.ages[index];
    }

    if (condition == Condition::Speed) {
        return ParticleLook3D::getVelocity(config, store, index).getLength();
    }

    return math::Vec3::distance(store.positions[index], place.getCenter());
}

bool EmitterSimulation3D::isPast(const EmitterConfig3D::Observer& observer, float value) noexcept {
    return observer.above ? value > *observer.above : value < *observer.below;
}

// An observer acts as its condition becomes true and waits for it to become false before it acts again.
void EmitterSimulation3D::observeParticles(std::size_t begin, Sink* sink) {
    using Condition = EmitterConfig3D::Observer::Condition;
    for (std::size_t watching = 0; watching < config.observers.size(); ++watching) {
        const EmitterConfig3D::Observer& observer = config.observers[watching];
        if (observer.condition == Condition::Count || observer.condition == Condition::Time) {
            continue;
        }

        const std::uint32_t bit = 1U << watching;
        for (std::size_t index = begin; index < store.size(); ++index) {
            if (observer.condition == Condition::Collision) {
                if (!store.flags.empty() && (store.flags[index] & ParticleStore3D::kHit) != 0) {
                    act(watching, describe(index), sink);
                }

                continue;
            }

            const bool held = (store.held[index] & bit) != 0;
            const bool holds = isPast(observer, getObserved(observer.condition, index));
            store.held[index] = holds ? store.held[index] | bit : store.held[index] & ~bit;
            if (holds && !held) {
                act(watching, describe(index), sink);
            }
        }
    }
}

void EmitterSimulation3D::observeEmitter(Sink* sink) {
    using Condition = EmitterConfig3D::Observer::Condition;
    for (std::size_t watching = 0; watching < config.observers.size(); ++watching) {
        const EmitterConfig3D::Observer& observer = config.observers[watching];
        if (observer.condition != Condition::Count && observer.condition != Condition::Time) {
            continue;
        }

        const std::uint32_t bit = 1U << watching;
        const bool held = (heldByEmitter & bit) != 0;
        const bool holds = isPast(observer, observer.condition == Condition::Count ? static_cast<float>(getCount()) : static_cast<float>(clock.getTime()));
        heldByEmitter = holds ? heldByEmitter | bit : heldByEmitter & ~bit;
        if (holds && !held) {
            act(watching, {.position = place.position, .velocity = velocity, .age = static_cast<float>(clock.getTime()), .color = math::Color::white()}, sink);
        }
    }
}

void EmitterSimulation3D::act(std::size_t observer, const ParticleEmitter3D::Particle& seen, Sink* sink) {
    using Action = EmitterConfig3D::Observer::Action;
    const EmitterConfig3D::Observer& entry = config.observers[observer];
    if (entry.action == Action::Emit) {
        const EmitterConfig3D::Observer::Emission& emission = entry.emission;
        const Birth birth{.from = seen.position, .to = seen.position, .inherited = seen.velocity * emission.inheritVelocity, .tint = emission.inheritColor ? seen.color : math::Color::white()};
        children[observerChildren[observer]]->spawn(EmissionClock3D::pick(emission.count, random), birth);
        return;
    }

    if (entry.action == Action::Change) {
        const EmitterConfig3D::Observer::Change& change = entry.change;
        rate = change.rate.value_or(rate);
        forces.gravity = change.gravity.value_or(forces.gravity);
        forces.damping = change.damping.value_or(forces.damping);
        forces.turbulence = change.turbulence.value_or(forces.turbulence);
        emitting = change.emitting.value_or(emitting);
        return;
    }

    if (sink == nullptr) {
        return;
    }

    if (entry.action == Action::Sound) {
        playSound(observer, seen, *sink);
    } else {
        tell(entry.name, seen, *sink);
    }
}

void EmitterSimulation3D::playSound(std::size_t observer, const ParticleEmitter3D::Particle& seen, Sink& sink) {
    const EmitterConfig3D::Observer::Sound& sound = config.observers[observer].sound;
    if (!sink.mixer.isPresent() || soundsPlayed[observer] >= sound.voices) {
        return;
    }

    const std::optional<HaylenHandle> bus = audio::MixerValues::findBus(sink.mixer, sound.bus);
    if (!bus) {
        throw std::invalid_argument(std::format("The observer of a particle emitter plays on the audio bus \"{}\", which does not exist. Add the bus before the emitter updates.", sound.bus));
    }

    audio::MixerClient::PlayOptions options = audio::MixerValues::makePlayOptions(*bus);
    options.volume = sound.volume;
    options.pitch = sound.pitch;
    options.pitchVariation = sound.pitchVariation;
    options.positional = true;
    options.emitter = audio::MixerValues::fromEmitter({.position = seen.position, .velocity = seen.velocity});

    ++soundsPlayed[observer];
    const audio::SoundObject played(sound.sound);
    static_cast<void>(sink.mixer.play(played.getClient(), options));
}

// The rows keep their storage between updates, the text of their names included.
void EmitterSimulation3D::tell(const std::string& name, const ParticleEmitter3D::Particle& seen, Sink& sink) {
    if (sink.used == sink.observations->size()) {
        sink.observations->emplace_back();
    }

    ParticleEmitter3D::Observation& row = (*sink.observations)[sink.used++];
    row.name = name;
    row.position = seen.position;
    row.velocity = seen.velocity;
    row.age = seen.age;
}

} // namespace haylen::particles3d
