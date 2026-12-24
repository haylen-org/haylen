#include "haylen/3d/particles/Emitter3D.hpp"

#include <cmath>
#include <stdexcept>
#include <utility>

#include "3d/particles/EmitterSimulation3D.hpp"
#include "3d/particles/EmitterView3D.hpp"
#include "3d/particles/ParticleKit3D.hpp"

namespace haylen::particles3d {

Emitter3D::Emitter3D(EmitterConfig3D config, std::uint64_t seed, std::shared_ptr<ParticleKit3D> sharedKit) : kit(std::move(sharedKit)), view(std::make_unique<EmitterView3D>()) {
    requireSounds(config);
    simulation = std::make_unique<EmitterSimulation3D>(std::move(config), seed, kit ? kit->getGpuSimulation() : nullptr);
}

Emitter3D::~Emitter3D() = default;

void Emitter3D::requireSounds(const EmitterConfig3D& config) const {
    if (EmitterSimulation3D::playsSounds(config) && (!kit || (kit->isRunning() && kit->getMixer() == nullptr))) {
        throw std::invalid_argument("A particle observer of the action \"sound\" plays through the audio of the app, which this emitter lacks. Make the emitter with the particles module of an app that keeps the plugin \"haylen.audio\".");
    }
}

void Emitter3D::update(float deltaSeconds) {
    step(deltaSeconds, nullptr, isWaiting());
}

void Emitter3D::update(float deltaSeconds, core::JobSystem& jobs) {
    step(deltaSeconds, &jobs, isWaiting());
}

bool Emitter3D::isWaiting() {
    return simulation->isWaiting();
}

void Emitter3D::step(float deltaSeconds, core::JobSystem* jobs, bool holds) {
    if (!(deltaSeconds >= 0.0F && std::isfinite(deltaSeconds))) {
        throw std::invalid_argument("The time of an update of a particle emitter must be a finite number of seconds of 0 or more.");
    }

    if (holds) {
        simulation->hold(deltaSeconds);
        return;
    }

    EmitterSimulation3D::Sink sink{.mixer = kit && kit->isRunning() ? kit->getMixer() : nullptr, .observations = &observations};
    simulation->update(deltaSeconds, jobs, sink);
    if (sink.used == 0) {
        return;
    }

    // A slot may update the emitter again, so the rows of this batch stay apart while the slots read them.
    std::vector<Observation> batch = std::exchange(observations, {});
    observed.emit(std::span<const Observation>(batch.data(), sink.used));
    if (observations.empty()) {
        observations = std::move(batch);
    }
}

void Emitter3D::hold() {
    simulation->hold(0.0F);
}

void Emitter3D::burst(std::size_t count) {
    simulation->burst(count);
}

void Emitter3D::clear() noexcept {
    simulation->clear();
}

void Emitter3D::restart() {
    simulation->restart();
}

std::size_t Emitter3D::getCount() const noexcept {
    return simulation->getCount();
}

EmitterConfig3D::Simulation Emitter3D::getSimulation() const noexcept {
    return simulation->getGpu() != nullptr ? EmitterConfig3D::Simulation::Gpu : EmitterConfig3D::Simulation::Cpu;
}

void Emitter3D::requireCpuParticles() const {
    if (simulation->getGpu() != nullptr) {
        throw std::logic_error("A particle emitter that simulates on the GPU keeps its particles on the GPU, so the CPU reads none of them. Simulate the emitter on the CPU to read its particles.");
    }
}

std::span<const math::Vec3> Emitter3D::getPositions() const {
    requireCpuParticles();
    return simulation->getStore().positions;
}

Emitter3D::Particle Emitter3D::getParticle(std::size_t index) const {
    if (index >= getCount()) {
        throw std::out_of_range("The particle emitter has no live particle at that index.");
    }

    requireCpuParticles();
    return simulation->describe(index);
}

bool Emitter3D::isAlive() const noexcept {
    return simulation->isAlive();
}

float Emitter3D::getCycleTime() const noexcept {
    return simulation->getClock().getTime();
}

const EmitterConfig3D& Emitter3D::getConfig() const noexcept {
    return simulation->getConfig();
}

void Emitter3D::setConfig(EmitterConfig3D value) {
    requireSounds(value);
    simulation->setConfig(std::move(value));
}

void Emitter3D::setAttractor(std::size_t index, math::Vec3 value) {
    simulation->setAttractor(index, value);
}

void Emitter3D::setCollisionWorld(std::shared_ptr<physics3d::World> world, std::uint32_t mask) {
    simulation->setCollisionWorld(world, mask);
}

void Emitter3D::setCollisionHeights(std::shared_ptr<const HeightField3D> heights) {
    simulation->setCollisionHeights(heights);
}

std::uint32_t Emitter3D::getCollisionMask() const noexcept {
    return simulation->getCollisionMask();
}

const std::shared_ptr<const HeightField3D>& Emitter3D::getCollisionHeights() const noexcept {
    return simulation->getCollisionHeights();
}

void Emitter3D::setCollisionField(const PlacedDistanceField3D& field) {
    simulation->setCollisionField(field);
}

const PlacedDistanceField3D& Emitter3D::getCollisionField() const noexcept {
    return simulation->getCollisionField();
}

void Emitter3D::setVectorField(const PlacedVectorField3D& field) {
    simulation->setVectorField(field);
}

const PlacedVectorField3D& Emitter3D::getVectorField() const noexcept {
    return simulation->getVectorField();
}

math::Vec3 Emitter3D::getPosition() const noexcept {
    return simulation->place.position;
}

void Emitter3D::setPosition(math::Vec3 value) {
    if (!value.isFinite()) {
        throw std::invalid_argument("The position of a particle emitter must be finite.");
    }

    simulation->place.position = value;
}

math::Quat Emitter3D::getRotation() const noexcept {
    return simulation->place.getRotation();
}

void Emitter3D::setRotation(const math::Quat& value) {
    const float length = value.getLengthSquared();
    if (!(length > 0.0F && std::isfinite(length))) {
        throw std::invalid_argument("The rotation of a particle emitter must be a finite rotation with a length above 0.");
    }

    simulation->place.setRotation(value);
}

float Emitter3D::getScale() const noexcept {
    return simulation->place.scale;
}

void Emitter3D::setScale(float value) {
    if (!(value >= 0.0F && std::isfinite(value))) {
        throw std::invalid_argument("The scale of a particle emitter must be a finite number of 0 or more.");
    }

    simulation->place.scale = value;
}

bool Emitter3D::isEmitting() const noexcept {
    return simulation->emitting;
}

void Emitter3D::setEmitting(bool value) noexcept {
    simulation->emitting = value;
}

void Emitter3D::prepare(graphics3d::RenderWorld3D& world) {
    if (kit && kit->isRunning()) {
        view->prepare(world, *simulation, *kit);
    }
}

void Emitter3D::see(const graphics3d::RenderWorld3D::View& seen) {
    view->see(seen);
}

bool Emitter3D::owns(graphics3d::MeshInstance3D instance) const noexcept {
    return view->owns(instance);
}

void Emitter3D::shiftOrigin(const math::DVec3& offset) {
    simulation->shiftOrigin(offset);
}

void Emitter3D::leave(graphics3d::RenderWorld3D& world) noexcept {
    view->leave(world);
}

} // namespace haylen::particles3d
