#include "3d/particles/EmitterCheck3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>

#include "3d/particles/ParticleLook3D.hpp"
#include "haylen/3d/graphics/Copies3D.hpp"
#include "haylen/3d/particles/MeshShape3D.hpp"
#include "haylen/graphics/ParticleKernels.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::particles3d {

void EmitterCheck3D::check(const EmitterConfig3D& config) {
    check(config, config.simulation);
}

void EmitterCheck3D::check(const EmitterConfig3D& config, EmitterConfig3D::Simulation simulation) {
    checkEmission(config, simulation);
    checkBursts(config);
    checkMotion(config);
    checkForces(config);
    checkCollision(config, simulation);
    checkSize(config);
    checkFrames(config);
    checkColors(config);
    checkTrail(config);
    checkLights(config);
    checkSurface(config);
    checkShape(config);
    checkModules(config);
    checkSubEmitters(config, simulation);
    if (simulation == EmitterConfig3D::Simulation::Gpu) {
        checkGpu(config);
    }

    if (config.observers.size() > kMaxObservers) {
        throw std::invalid_argument(std::format("A particle emitter takes at most {} observers.", kMaxObservers));
    }

    for (const EmitterConfig3D::Observer& observer : config.observers) {
        checkObserver(observer, simulation);
    }
}

bool EmitterCheck3D::isAtLeastZero(float value) noexcept {
    return value >= 0.0F && std::isfinite(value);
}

bool EmitterCheck3D::isShare(float value) noexcept {
    return value >= 0.0F && value <= 1.0F;
}

bool EmitterCheck3D::isFinite(math::Color color) noexcept {
    return std::isfinite(color.r) && std::isfinite(color.g) && std::isfinite(color.b) && std::isfinite(color.a);
}

bool EmitterCheck3D::isFinite(const std::vector<math::Color>& colors) noexcept {
    return std::ranges::all_of(colors, [](math::Color color) { return isFinite(color); });
}

bool EmitterCheck3D::isSpace(const math::Box3D& box) noexcept {
    return box.min.isFinite() && box.max.isFinite() && box.max.x > box.min.x && box.max.y > box.min.y && box.max.z > box.min.z;
}

bool EmitterCheck3D::isTurbulence(const EmitterConfig3D::Turbulence& turbulence) noexcept {
    return std::isfinite(turbulence.strength) && std::isfinite(turbulence.speed) && turbulence.frequency > 0.0F && std::isfinite(turbulence.frequency);
}

void EmitterCheck3D::requireRange(std::string_view what, math::FloatRange range) {
    if (!std::isfinite(range.min) || !std::isfinite(range.max) || range.min > range.max) {
        throw std::invalid_argument(std::format("The {} of a particle emitter needs finite numbers, with the minimum of a range at most its maximum.", what));
    }
}

void EmitterCheck3D::requireSizes(std::string_view what, math::FloatRange range) {
    requireRange(what, range);
    if (range.min < 0.0F) {
        throw std::invalid_argument(std::format("The {} of a particle emitter must be at least 0.", what));
    }
}

void EmitterCheck3D::checkGpu(const EmitterConfig3D& config) {
    using Condition = EmitterConfig3D::Observer::Condition;
    if (config.collision.type == EmitterConfig3D::Collision::Type::World) {
        throw std::invalid_argument("The particles of an emitter that simulates on the GPU collide with the floor, with bounds, with heights, with a distance field or with the depth of the view, and not with the bodies of a physics world. Simulate the emitter on the CPU for them.");
    }

    for (const EmitterConfig3D::Module& module : config.modules) {
        graphics::ParticleKernels::require({.module = module.name, .package = module.client.getKernel(), .program = module.client.getKernelProgram()});
    }

    if (config.trail.length > 0) {
        throw std::invalid_argument("The particles of an emitter that simulates on the GPU leave no trails. Simulate the emitter on the CPU for them.");
    }

    // clang-format off
    const bool watches = std::ranges::any_of(config.observers, [](const EmitterConfig3D::Observer& observer) {
        return observer.condition != Condition::Count && observer.condition != Condition::Time;
    });
    // clang-format on
    if (watches) {
        throw std::invalid_argument("The observers of an emitter that simulates on the GPU watch its \"count\" and its \"time\", since the CPU reads none of its particles. Simulate the emitter on the CPU for the other conditions.");
    }
}

void EmitterCheck3D::checkEmission(const EmitterConfig3D& config, EmitterConfig3D::Simulation simulation) {
    const std::size_t most = simulation == EmitterConfig3D::Simulation::Gpu ? kMaxGpuParticles : graphics3d::Copies3D::kMaxCount;
    if (config.maxParticles == 0 || config.maxParticles > most) {
        throw std::invalid_argument(std::format("A particle emitter of 3D holds from 1 to {} particles on the CPU and to {} on the GPU.", graphics3d::Copies3D::kMaxCount, kMaxGpuParticles));
    }

    if (!isAtLeastZero(config.rate) || !(config.lifetime.min > 0.0F && config.lifetime.max >= config.lifetime.min && std::isfinite(config.lifetime.max))) {
        throw std::invalid_argument("Particles need a finite, non-negative rate and a positive lifetime range.");
    }

    if (!isAtLeastZero(config.duration) || !(config.prewarm >= 0.0F && config.prewarm <= kMaxPrewarm)) {
        throw std::invalid_argument("Particle durations must be finite and not negative, and prewarm times must be from 0 to 60 seconds.");
    }

    if (config.cycle != EmitterConfig3D::Cycle::Endless && config.duration < kMinimumCycle) {
        throw std::invalid_argument("A particle emitter that plays once or loops needs a duration of at least 0.001 seconds.");
    }

    if (!isAtLeastZero(config.delay) || !isAtLeastZero(config.rateOverDistance)) {
        throw std::invalid_argument("A particle delay and a rate over distance must be finite and not negative.");
    }
}

void EmitterCheck3D::checkBursts(const EmitterConfig3D& config) {
    std::int64_t firings = 0;
    for (const EmitterConfig3D::Burst& burst : config.bursts) {
        if (burst.cycles < 1 || !isAtLeastZero(burst.interval) || burst.count.min > burst.count.max || !isShare(burst.probability)) {
            throw std::invalid_argument("A particle burst needs at least one cycle, an interval of at least 0, a count range whose minimum is at most its maximum and a probability from 0 to 1.");
        }

        const float last = burst.time + burst.interval * static_cast<float>(burst.cycles - 1);
        if (!(burst.time >= 0.0F && std::isfinite(last)) || (config.cycle != EmitterConfig3D::Cycle::Endless && last > config.duration)) {
            throw std::invalid_argument("Particle bursts need a time inside the emission cycle.");
        }

        firings += burst.cycles;
    }

    if (firings > kMaxFirings) {
        throw std::invalid_argument(std::format("The bursts of a particle emitter fire at most {} times together.", kMaxFirings));
    }
}

void EmitterCheck3D::checkMotion(const EmitterConfig3D& config) {
    requireRange("speed", config.speed);
    requireRange("radial acceleration", config.radialAcceleration);
    requireRange("tangential acceleration", config.tangentialAcceleration);
    requireRange("rotation", config.rotation);
    requireRange("spin", config.spin);
    if (!config.direction.isFinite() || config.direction.isZero()) {
        throw std::invalid_argument("The direction of a particle emitter must be a finite vector with a length above 0.");
    }

    if (!(config.spread >= 0.0F && config.spread <= math::Math::kTau)) {
        throw std::invalid_argument("The spread of a particle emitter must be from 0 to a full turn in radians.");
    }

    if (!std::isfinite(config.inheritVelocity) || !config.gravity.isFinite() || !std::isfinite(config.damping)) {
        throw std::invalid_argument("The inherited velocity, the gravity and the damping of a particle emitter must be finite.");
    }

    if (config.rotationAxis && (!config.rotationAxis->isFinite() || config.rotationAxis->isZero())) {
        throw std::invalid_argument("The rotation axis of a particle emitter must be a finite vector with a length above 0.");
    }
}

void EmitterCheck3D::checkForces(const EmitterConfig3D& config) {
    if (!isTurbulence(config.turbulence)) {
        throw std::invalid_argument("Particle turbulence needs a finite strength and speed and a positive frequency.");
    }

    for (const EmitterConfig3D::Attractor& attractor : config.attractors) {
        if (!attractor.position.isFinite() || !std::isfinite(attractor.strength) || !isAtLeastZero(attractor.radius) || !isAtLeastZero(attractor.killRadius)) {
            throw std::invalid_argument("A particle attractor needs a finite position and strength and a radius and a kill radius of at least 0.");
        }
    }

    if (config.bounds && !isSpace(*config.bounds)) {
        throw std::invalid_argument("Particle bounds need a finite box with a size above 0 along every axis.");
    }
}

void EmitterCheck3D::checkCollision(const EmitterConfig3D& config, EmitterConfig3D::Simulation simulation) {
    const EmitterConfig3D::Collision& collision = config.collision;
    if (!isAtLeastZero(collision.bounce) || !isShare(collision.friction) || !isShare(collision.lifeLoss) || !std::isfinite(collision.y)) {
        throw std::invalid_argument("Particle collision needs a finite height, a bounce of at least 0, and a friction and a life loss from 0 to 1.");
    }

    if (!isAtLeastZero(collision.sizeScale)) {
        throw std::invalid_argument("Particle collision needs a finite size scale of at least 0.");
    }

    if (collision.type == EmitterConfig3D::Collision::Type::Bounds && !isSpace(collision.area)) {
        throw std::invalid_argument("Particle collision with bounds needs a finite area with a size above 0 along every axis.");
    }

    if (!(collision.thickness > 0.0F && std::isfinite(collision.thickness))) {
        throw std::invalid_argument("Particle collision needs a finite thickness above 0.");
    }

    if (collision.type == EmitterConfig3D::Collision::Type::Depth && simulation != EmitterConfig3D::Simulation::Gpu) {
        throw std::invalid_argument("Only the particles of an emitter that simulates on the GPU collide with the depth of the view, which the CPU never reads. Give the emitter the simulation \"gpu\".");
    }
}

void EmitterCheck3D::checkSize(const EmitterConfig3D& config) {
    requireSizes("start size", config.startSize);
    requireSizes("end size", config.endSize);
    if (config.endSizeScale) {
        requireSizes("end size scale", *config.endSizeScale);
    }

    if (!(config.aspect.min > 0.0F && config.aspect.max >= config.aspect.min && std::isfinite(config.aspect.max)) || !isAtLeastZero(config.stretch) || !isAtLeastZero(config.rotationStep)) {
        throw std::invalid_argument("A particle stretch and rotation step must be at least 0, and an aspect must be positive.");
    }
}

void EmitterCheck3D::checkFrames(const EmitterConfig3D& config) {
    const EmitterConfig3D::FrameGrid& grid = config.frameGrid;
    const bool cuts = grid.columns > 0 || grid.rows > 0;
    if (!config.frames.empty() && cuts) {
        throw std::invalid_argument("A particle emitter takes either frames or a frame grid, not both.");
    }

    if (cuts && (grid.columns < 1 || grid.rows < 1 || grid.count < 0 || std::int64_t{grid.columns} * grid.rows > kMaxFrames || grid.count > grid.columns * grid.rows)) {
        throw std::invalid_argument("A particle frame grid needs at least one column and one row, at most 65536 cells and a count of at most its cells.");
    }

    if (!config.frames.empty()) {
        const math::Vec2 size = config.texture.isValid() ? config.texture.getSize() : math::Vec2{};
        const bool inside = std::ranges::all_of(config.frames, [size](const math::Rect2D& frame) { return frame.x >= 0.0F && frame.y >= 0.0F && frame.width > 0.0F && frame.height > 0.0F && frame.getRight() <= size.x && frame.getBottom() <= size.y; });
        if (!inside) {
            throw std::invalid_argument("The frames of a particle emitter must lie inside its texture and have a size above 0.");
        }
    }

    if (!(config.frameRate > 0.0F && std::isfinite(config.frameRate))) {
        throw std::invalid_argument("A particle frame rate must be positive and finite.");
    }
}

void EmitterCheck3D::checkColors(const EmitterConfig3D& config) {
    if (config.colors.empty() || !isFinite(config.colors) || !isFinite(config.tints)) {
        throw std::invalid_argument("A particle emitter needs at least one color, and colors and tints of finite numbers.");
    }

    ParticleLook3D::checkTimes(config.colorTimes, config.colors.size());
}

void EmitterCheck3D::checkTrail(const EmitterConfig3D& config) {
    const EmitterConfig3D::ParticleTrail& trail = config.trail;
    const bool holds = trail.length <= kMaxTrailLength && (trail.length == 0 || (trail.length + 1) * config.maxParticles <= kMaxTrailPoints);
    if (!holds || !(trail.lifetime > 0.0F && std::isfinite(trail.lifetime)) || !isAtLeastZero(trail.widthStart) || !isAtLeastZero(trail.widthEnd) || trail.colors.empty() || !isFinite(trail.colors)) {
        throw std::invalid_argument("A particle trail holds at most 64 points, 131072 points with the particles themselves across the whole emitter, and needs a positive lifetime, widths of at least 0 and at least one color.");
    }
}

void EmitterCheck3D::checkLights(const EmitterConfig3D& config) {
    if (config.light) {
        const EmitterConfig3D::Light& light = *config.light;
        if (!light.offset.isFinite() || !isFinite(light.color) || !(light.radius > 0.0F && std::isfinite(light.radius)) || !isAtLeastZero(light.intensity) || !isAtLeastZero(light.flicker.speed) || !isShare(light.flicker.amount)) {
            throw std::invalid_argument("A particle light needs a positive radius, an intensity and a flicker speed of at least 0 and a flicker amount from 0 to 1.");
        }
    }

    if (config.particleLights) {
        const EmitterConfig3D::ParticleLights& lights = *config.particleLights;
        if (!(lights.radius > 0.0F && std::isfinite(lights.radius)) || !isAtLeastZero(lights.intensity) || lights.max > kMaxParticleLights) {
            throw std::invalid_argument("Particle lights need a positive radius, an intensity of at least 0 and at most 256 lights.");
        }
    }
}

void EmitterCheck3D::checkSurface(const EmitterConfig3D& config) {
    if (config.mesh.isValid() && config.materials.empty()) {
        throw std::invalid_argument("A particle emitter that draws a mesh needs at least one material for it.");
    }

    if (config.mesh.isValid() && (config.facing == EmitterConfig3D::Facing::Horizontal || config.facing == EmitterConfig3D::Facing::Vertical)) {
        throw std::invalid_argument("The meshes of a particle emitter turn around their axis with the facing \"camera\" or along their velocity with \"velocity\", while \"horizontal\" and \"vertical\" belong to its quads.");
    }

    if (std::ranges::any_of(config.materials, [](const graphics3d::Material3D& material) { return !material.isValid(); })) {
        throw std::invalid_argument("The materials of a particle emitter must be valid.");
    }

    if (config.texture.isValid() && config.texture.getType() != gpu::Device::TextureType::Flat) {
        throw std::invalid_argument("A particle emitter needs a flat texture.");
    }

    using Blend = graphics3d::Material3D::Blend;
    if (config.blend == Blend::Custom) {
        throw std::invalid_argument("The blend \"custom\" of particles needs the equation of a material. Give the emitter its material in \"materials\".");
    }

    if (!isAtLeastZero(config.softDistance)) {
        throw std::invalid_argument("The soft distance of a particle emitter must be a finite number of meters of at least 0.");
    }

    if (config.renderOrder < graphics3d::Material3D::kMinRenderOrder || config.renderOrder > graphics3d::Material3D::kMaxRenderOrder) {
        throw std::invalid_argument(std::format("The render order of a particle emitter must be from {} to {}.", graphics3d::Material3D::kMinRenderOrder, graphics3d::Material3D::kMaxRenderOrder));
    }
}

void EmitterCheck3D::checkShape(const EmitterConfig3D& config) {
    using Shape = EmitterConfig3D::Shape;
    const math::Vec3 size = config.shapeSize;
    if (!isAtLeastZero(size.x) || !isAtLeastZero(size.y) || !isAtLeastZero(size.z) || !isAtLeastZero(config.shapeThickness)) {
        throw std::invalid_argument("The shape size and the shape thickness of a particle emitter must be finite and at least 0.");
    }

    const float turn = config.shapeRotation.getLengthSquared();
    if (!(std::isfinite(turn) && turn > 0.0F)) {
        throw std::invalid_argument("The shape rotation of a particle emitter must be a rotation.");
    }

    if (config.shape != Shape::Mesh && config.shape != Shape::MeshVolume && config.shape != Shape::MeshEdge) {
        return;
    }

    if (!config.shapeMesh) {
        throw std::invalid_argument("The shapes \"mesh\", \"meshVolume\" and \"meshEdge\" of a particle emitter need a shape mesh.");
    }

    if (config.shape == Shape::MeshVolume && !config.shapeMesh->hasVolume()) {
        throw std::invalid_argument("The shape \"meshVolume\" of a particle emitter needs a closed mesh, whose surface leaves no gap.");
    }

    if (config.shape == Shape::MeshEdge && !config.shapeMesh->hasEdges()) {
        throw std::invalid_argument("The shape \"meshEdge\" of a particle emitter needs a mesh with an edge as sharp as the edge angle of its shape mesh.");
    }
}

void EmitterCheck3D::requireModule(const EmitterConfig3D::Module& module) {
    if (module.lifetime.isEnded()) {
        throw std::logic_error(std::format("The particle module \"{}\" left its registry while an emitter still named it. Remove a module once the emitters that name it ended.", module.name));
    }
}

void EmitterCheck3D::checkModules(const EmitterConfig3D& config) {
    for (const EmitterConfig3D::Module& module : config.modules) {
        if (!module.client.isPresent()) {
            throw std::invalid_argument(std::format("A particle emitter names the module \"{}\", which no plugin added.", module.name));
        }

        if (module.lifetime.isEnded()) {
            throw std::invalid_argument(std::format("A particle emitter names the module \"{}\", which left its registry.", module.name));
        }
    }
}

void EmitterCheck3D::checkSubEmitters(const EmitterConfig3D& config, EmitterConfig3D::Simulation simulation) {
    for (const EmitterConfig3D::SubEmitter& sub : config.subEmitters) {
        if (!sub.config || sub.count.min > sub.count.max || !isAtLeastZero(sub.rate) || !isShare(sub.probability) || !std::isfinite(sub.inheritVelocity)) {
            throw std::invalid_argument("A particle sub-emitter needs an effect, a count range whose minimum is at most its maximum, a finite rate of at least 0 and a probability from 0 to 1.");
        }

        check(*sub.config, simulation);
    }
}

// A collision happens or not, while every other condition compares its number with one bound.
void EmitterCheck3D::checkObserver(const EmitterConfig3D::Observer& observer, EmitterConfig3D::Simulation simulation) {
    const std::string_view condition = core::EnumNames<EmitterConfig3D::Observer::Condition>::name(observer.condition);
    const bool compares = observer.above.has_value() || observer.below.has_value();
    if (observer.condition == EmitterConfig3D::Observer::Condition::Collision) {
        if (compares) {
            throw std::invalid_argument("A particle observer of the condition \"collision\" takes neither \"above\" nor \"below\", since a particle hits something or it does not.");
        }
    } else if (observer.above.has_value() == observer.below.has_value()) {
        throw std::invalid_argument(std::format("A particle observer of the condition \"{}\" needs either \"above\" or \"below\".", condition));
    }

    if (compares && !std::isfinite(observer.above ? *observer.above : *observer.below)) {
        throw std::invalid_argument(std::format("The bound of a particle observer of the condition \"{}\" must be a finite number.", condition));
    }

    checkAction(observer, simulation);
}

void EmitterCheck3D::checkAction(const EmitterConfig3D::Observer& observer, EmitterConfig3D::Simulation simulation) {
    switch (observer.action) {
    case EmitterConfig3D::Observer::Action::Emit: {
        const EmitterConfig3D::Observer::Emission& emission = observer.emission;
        if (!emission.config || emission.count.min > emission.count.max || !std::isfinite(emission.inheritVelocity)) {
            throw std::invalid_argument("A particle observer of the action \"emit\" needs an effect, a count range whose minimum is at most its maximum and a finite inherited velocity.");
        }

        check(*emission.config, simulation);
        return;
    }
    case EmitterConfig3D::Observer::Action::Change: {
        const EmitterConfig3D::Observer::Change& change = observer.change;
        if (!change.rate && !change.gravity && !change.damping && !change.turbulence && !change.emitting) {
            throw std::invalid_argument("A particle observer of the action \"change\" needs a rate, a gravity, a damping, a turbulence or whether the emitter emits.");
        }

        if ((change.rate && !isAtLeastZero(*change.rate)) || (change.gravity && !change.gravity->isFinite()) || (change.damping && !std::isfinite(*change.damping)) || (change.turbulence && !isTurbulence(*change.turbulence))) {
            throw std::invalid_argument("The change of a particle observer needs a finite rate of at least 0, a finite gravity and damping, and a turbulence with a finite strength and speed and a positive frequency.");
        }

        return;
    }
    case EmitterConfig3D::Observer::Action::Sound: {
        const EmitterConfig3D::Observer::Sound& sound = observer.sound;
        if (!sound.sound.isValid() || !isAtLeastZero(sound.volume) || !(sound.pitch > 0.0F && std::isfinite(sound.pitch)) || !isShare(sound.pitchVariation) || sound.voices == 0) {
            throw std::invalid_argument("A particle observer of the action \"sound\" needs a sound, a volume of at least 0, a positive pitch, a pitch variation from 0 to 1 and at least one voice.");
        }

        return;
    }
    case EmitterConfig3D::Observer::Action::Event:
        if (observer.name.empty()) {
            throw std::invalid_argument("A particle observer of the action \"event\" needs a name, which its events carry.");
        }

        return;
    }
}

} // namespace haylen::particles3d
