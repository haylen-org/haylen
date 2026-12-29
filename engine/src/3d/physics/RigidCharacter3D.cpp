#include "haylen/3d/physics/RigidCharacter3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <utility>

#include "3d/physics/CharacterChecks3D.hpp"
#include "3d/physics/QueryValidator3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/RigidCharacterMotion3D.hpp"
#include "haylen/math/AngleLimit.hpp"
#include "haylen/physics/StateBytes.hpp"

namespace haylen::physics3d {

void RigidCharacter3D::describe(core::TypeBuilder<RigidCharacter3D>& type) {
    type.name("RigidCharacter3D");
    type.validity<&RigidCharacter3D::isValid>();
    type.property<&RigidCharacter3D::getVelocity, &RigidCharacter3D::setVelocity>("velocity", {.flags = {.serialize = true, .animate = true, .inspect = true}, .unit = "meters per second"});
    type.property<&RigidCharacter3D::isOnGround>("onGround", {.flags = {.inspect = true}});
}

// The character finds its ground once as it is made and again after every step, where the solver moved its body.
RigidCharacter3D::RigidCharacter3D(PhysicsWorld3D& owner, Options settings) : world(owner), options(std::move(settings)) {
    if (world.isDestroyed()) {
        throw std::logic_error("The 3D physics world was destroyed.");
    }

    check(options);
    CharacterChecks3D::checkShape(world, options.shape);
    QueryValidator3D::checkTransform({.position = options.position, .rotation = options.rotation});
    options.rotation = options.rotation.getNormalized();
    options.maxSlopeAngle = math::AngleLimit::quarterTurn().toExact(options.maxSlopeAngle);
    motion = world.changeSimulation().createRigidCharacter(options);
    body = world.adoptBody(motion->getBodyId());
    motion->findGround();
    hook = world.addStepHook(PhysicsWorld3D::StepPhase::After, [this](float) { motion->findGround(); });
    ending = world.addDestroyHook([this] { destroy(); });
    world.rigidCharacters.push_back(this);
    world.addHelper(*this);
}

RigidCharacter3D::~RigidCharacter3D() {
    destroy();
}

// The body leaves the count of the world before the motion takes it out of the simulation.
void RigidCharacter3D::destroy() noexcept {
    if (motion == nullptr) {
        return;
    }

    // Ending the lifetime may let go of the last share of the character, which stays until the call ends.
    const std::shared_ptr<RigidCharacter3D> held = weak_from_this().lock();
    std::erase(world.rigidCharacters, this);
    world.removeHelper(*this);
    hook.disconnect();
    ending.disconnect();
    world.forgetBody(body.getId());
    motion.reset();
    lifetime.end();
}

void RigidCharacter3D::check(const Options& value) const {
    CharacterChecks3D::checkUp(value.up);
    CharacterChecks3D::checkSlope(value.maxSlopeAngle);
    const std::array<float, 2> amounts{value.friction, value.gravityScale};
    if (!Body3D::holdsMass(value.mass) || !std::ranges::all_of(amounts, [](float each) { return std::isfinite(each) && each >= 0.0F; })) {
        throw std::invalid_argument("The mass of a 3D rigid character must be a number from 1e-9 to 1e15 kilograms, and its friction and gravity scale finite numbers of zero or more.");
    }
}

void RigidCharacter3D::requireLive() const {
    if (motion == nullptr) {
        throw std::logic_error("The 3D rigid character was destroyed.");
    }
}

void RigidCharacter3D::setOptions(const Options& value) {
    requireLive();
    check(value);
    const bool sameBody = value.mass == options.mass && value.friction == options.friction && value.gravityScale == options.gravityScale && value.category == options.category && value.mask == options.mask;
    if (!sameBody) {
        throw std::invalid_argument("The mass, friction, gravity scale, category and mask of a 3D rigid character are those of its body. Change them through the body.");
    }

    options.up = value.up;
    options.maxSlopeAngle = math::AngleLimit::quarterTurn().toExact(value.maxSlopeAngle);
    motion->configure(options);
}

math::Vec3 RigidCharacter3D::getVelocity() const {
    requireLive();
    return motion->getVelocity();
}

void RigidCharacter3D::setVelocity(math::Vec3 value) {
    requireLive();
    if (!value.isFinite()) {
        throw std::invalid_argument("The velocity of a 3D rigid character must be a vector of finite numbers.");
    }

    motion->setVelocity(value);
}

Body3D::Transform RigidCharacter3D::getTransform() const {
    requireLive();
    return motion->getTransform();
}

void RigidCharacter3D::setTransform(const Body3D::Transform& value) {
    requireLive();
    QueryValidator3D::checkTransform(value);
    motion->setTransform({.position = value.position, .rotation = value.rotation.getNormalized()});
    motion->findGround();
    world.restartMotion(body.getId());
}

CharacterGround3D RigidCharacter3D::getGround() const {
    requireLive();
    return CharacterGround3D::resolve(world, motion->getGround());
}

bool RigidCharacter3D::isOnGround() const {
    return getGround().state == CharacterGround3D::State::OnGround;
}

bool RigidCharacter3D::switchShape(std::shared_ptr<const CollisionShape3D> value) {
    requireLive();
    CharacterChecks3D::checkShape(world, value);
    if (!motion->setShape(value, CharacterFit3D::Checked)) {
        return false;
    }

    options.shape = std::move(value);
    return true;
}

Body3D RigidCharacter3D::getBody() const {
    requireLive();
    return body;
}

void RigidCharacter3D::saveState(WorldState3D::Writer& state) const {
    state.write(options.up);
    state.write(options.maxSlopeAngle);
    state.share(options.shape);
}

// The shape comes back without a look at the room around it, since the geometry of the world comes back after it, and only when it differs, so a character that kept its shape keeps the contacts of its body.
bool RigidCharacter3D::restoreState(WorldState3D::Reader& state) {
    std::shared_ptr<const CollisionShape3D> shape;
    if (!state.read(options.up) || !state.read(options.maxSlopeAngle) || !state.take(shape)) {
        return false;
    }

    if (shape != options.shape) {
        static_cast<void>(motion->setShape(shape, CharacterFit3D::Forced));
        options.shape = std::move(shape);
    }

    motion->configure(options);
    return true;
}

void RigidCharacter3D::hashLayout(core::Fnv1a<std::uint64_t>& hash) const {
    hash.mix(kStateKind);
}

void RigidCharacter3D::hashState(core::Fnv1a<std::uint64_t>& hash) const {
    physics::StateBytes::mix(hash, {options.up.x, options.up.y, options.up.z, options.maxSlopeAngle});
}

} // namespace haylen::physics3d
