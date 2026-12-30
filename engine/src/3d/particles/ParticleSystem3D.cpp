#include "haylen/3d/particles/ParticleSystem3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "haylen/core/JobSystem.hpp"

namespace haylen::particles3d {

ParticleSystem3D::ParticleSystem3D(const ParticleEffect3D& effect, std::uint64_t seed, const std::shared_ptr<ParticleKit3D>& kit) {
    if (!effect.isComposite()) {
        emitters.push_back({.emitter = std::make_shared<ParticleEmitter3D>(effect.config, seed, kit)});
        return;
    }

    for (std::size_t index = 0; index < effect.parts.size(); ++index) {
        const ParticleEffect3D::Part& part = effect.parts[index];
        if (!part.offset.isFinite()) {
            throw std::invalid_argument("The offset of an emitter of a composite particle effect must be finite.");
        }

        emitters.push_back({.name = part.name, .offset = part.offset, .scale = part.scale, .emitter = std::make_shared<ParticleEmitter3D>(part.config, seed + index * 977U, kit)});
    }

    place();
}

void ParticleSystem3D::place() {
    for (const Placed& placed : emitters) {
        placed.emitter->setPosition(position + rotation.rotate(placed.offset) * scale);
        placed.emitter->setRotation(rotation);
        placed.emitter->setScale(scale * placed.scale);
    }
}

void ParticleSystem3D::hold() {
    place();
    for (const Placed& placed : emitters) {
        placed.emitter->hold();
    }
}

void ParticleSystem3D::carry() {
    place();
    for (const Placed& placed : emitters) {
        placed.emitter->carry();
    }
}

bool ParticleSystem3D::isEndless() const noexcept {
    return std::ranges::all_of(emitters, [](const Placed& placed) { return placed.emitter->isEndless() || !placed.emitter->isAlive(); });
}

float ParticleSystem3D::getSettleSeconds() const noexcept {
    float longest = 0.0F;
    for (const Placed& placed : emitters) {
        longest = std::max(longest, placed.emitter->getSettleSeconds());
    }

    return longest;
}

// The emitters stand at their offsets around the system, so only one that stands at its center holds its place as the system turns.
bool ParticleSystem3D::isSameTurned() const noexcept {
    return std::ranges::all_of(emitters, [](const Placed& placed) { return placed.offset.isZero() && placed.emitter->isSameTurned(); });
}

std::uint64_t ParticleSystem3D::getChanges() const noexcept {
    std::uint64_t changes = 0;
    for (const Placed& placed : emitters) {
        changes += placed.emitter->getChanges();
    }

    return changes;
}

std::optional<math::Box3D> ParticleSystem3D::getShownBox() const {
    std::optional<math::Box3D> box;
    for (const Placed& placed : emitters) {
        if (const std::optional<math::Box3D> shown = placed.emitter->getShownBox()) {
            box = box ? box->merged(*shown) : *shown;
        }
    }

    return box;
}

void ParticleSystem3D::setPosition(math::Vec3 value) {
    if (!value.isFinite()) {
        throw std::invalid_argument("The position of a particle system must be finite.");
    }

    position = value;
    place();
}

void ParticleSystem3D::setRotation(const math::Quat& value) {
    const float length = value.getLengthSquared();
    if (!(length > 0.0F && std::isfinite(length))) {
        throw std::invalid_argument("The rotation of a particle system must be a finite rotation with a length above 0.");
    }

    rotation = value.getNormalized();
    place();
}

void ParticleSystem3D::setScale(float value) {
    if (!(value >= 0.0F && std::isfinite(value))) {
        throw std::invalid_argument("The scale of a particle system must be a finite number of 0 or more.");
    }

    scale = value;
    place();
}

void ParticleSystem3D::update(float deltaSeconds) {
    step(deltaSeconds, nullptr);
}

void ParticleSystem3D::update(float deltaSeconds, core::JobSystem& jobs) {
    step(deltaSeconds, &jobs);
}

// Every emitter is asked, so their programs compile side by side, and the parts of an effect hold their time together until all of them run.
void ParticleSystem3D::step(float deltaSeconds, core::JobSystem* jobs) {
    place();
    bool holds = false;
    for (const Placed& placed : emitters) {
        holds = placed.emitter->isWaiting() || holds;
    }

    for (const Placed& placed : emitters) {
        placed.emitter->step(deltaSeconds, jobs, holds);
    }
}

void ParticleSystem3D::restart() {
    place();
    for (const Placed& placed : emitters) {
        placed.emitter->restart();
    }
}

void ParticleSystem3D::clear() noexcept {
    for (const Placed& placed : emitters) {
        placed.emitter->clear();
    }
}

std::size_t ParticleSystem3D::getCount() const noexcept {
    std::size_t count = 0;
    for (const Placed& placed : emitters) {
        count += placed.emitter->getCount();
    }

    return count;
}

bool ParticleSystem3D::isAlive() const noexcept {
    return std::ranges::any_of(emitters, [](const Placed& placed) { return placed.emitter->isAlive(); });
}

bool ParticleSystem3D::isEmitting() const noexcept {
    return std::ranges::any_of(emitters, [](const Placed& placed) { return placed.emitter->isEmitting(); });
}

void ParticleSystem3D::setEmitting(bool value) noexcept {
    for (const Placed& placed : emitters) {
        placed.emitter->setEmitting(value);
    }
}

void ParticleSystem3D::setCollisionWorld(const std::shared_ptr<physics3d::PhysicsWorld3D>& world, std::uint32_t mask) {
    for (const Placed& placed : emitters) {
        placed.emitter->setCollisionWorld(world, mask);
    }
}

void ParticleSystem3D::setCollisionHeights(const std::shared_ptr<const HeightField3D>& heights) {
    for (const Placed& placed : emitters) {
        placed.emitter->setCollisionHeights(heights);
    }
}

void ParticleSystem3D::setCollisionField(const PlacedDistanceField3D& field) {
    for (const Placed& placed : emitters) {
        placed.emitter->setCollisionField(field);
    }
}

void ParticleSystem3D::setVectorField(const PlacedVectorField3D& field) {
    for (const Placed& placed : emitters) {
        placed.emitter->setVectorField(field);
    }
}

const ParticleSystem3D::Placed& ParticleSystem3D::at(std::size_t index) const {
    if (index >= emitters.size()) {
        throw std::out_of_range("The particle system has no emitter at that index.");
    }

    return emitters[index];
}

const std::shared_ptr<ParticleEmitter3D>& ParticleSystem3D::getEmitter(std::size_t index) const {
    return at(index).emitter;
}

const std::string& ParticleSystem3D::getName(std::size_t index) const {
    return at(index).name;
}

std::shared_ptr<ParticleEmitter3D> ParticleSystem3D::findEmitter(std::string_view name) const {
    const auto found = std::ranges::find_if(emitters, [name](const Placed& placed) { return placed.name == name; });
    return found != emitters.end() ? found->emitter : nullptr;
}

void ParticleSystem3D::prepare(graphics3d::RenderWorld3D& world) {
    for (const Placed& placed : emitters) {
        placed.emitter->prepare(world);
    }
}

void ParticleSystem3D::see(const graphics3d::RenderWorld3D::View& seen) {
    for (const Placed& placed : emitters) {
        placed.emitter->see(seen);
    }
}

bool ParticleSystem3D::owns(graphics3d::MeshInstance3D instance) const noexcept {
    return std::ranges::any_of(emitters, [instance](const Placed& placed) { return placed.emitter->owns(instance); });
}

void ParticleSystem3D::shiftOrigin(const math::DVec3& offset) {
    position = offset.rebase(position);
    for (const Placed& placed : emitters) {
        placed.emitter->shiftOrigin(offset);
    }
}

void ParticleSystem3D::leave(graphics3d::RenderWorld3D& world) noexcept {
    for (const Placed& placed : emitters) {
        placed.emitter->leave(world);
    }
}

} // namespace haylen::particles3d
