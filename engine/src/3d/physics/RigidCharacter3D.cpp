#include "haylen/3d/physics/RigidCharacter3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "3d/physics/CharacterChecks3D.hpp"
#include "3d/physics/QueryValidator3D.hpp"
#include "haylen/3d/physics/RigidCharacterMotion3D.hpp"
#include "haylen/3d/physics/World.hpp"

namespace haylen::physics3d {

// The character finds its ground once as it is made and again after every step, where the solver moved its body.
RigidCharacter3D::RigidCharacter3D(World& owner, Options settings) : world(owner), options(std::move(settings)) {
    if (world.isDestroyed()) {
        throw std::logic_error("The 3D physics world was destroyed.");
    }

    check(options);
    CharacterChecks3D::checkShape(world, options.shape);
    QueryValidator3D::checkTransform({.position = options.position, .rotation = options.rotation});
    options.rotation = options.rotation.getNormalized();
    motion = world.changeSimulation().createRigidCharacter(options);
    body = world.adoptBody(motion->getBodyId());
    motion->findGround();
    hook = world.addStepHook(World::StepPhase::After, [this](float) { motion->findGround(); });
    ending = world.addDestroyHook([this] { destroy(); });
}

RigidCharacter3D::~RigidCharacter3D() {
    destroy();
}

// The body leaves the count of the world before the motion takes it out of the simulation.
void RigidCharacter3D::destroy() noexcept {
    if (motion == nullptr) {
        return;
    }

    world.removeStepHook(hook);
    world.removeDestroyHook(ending);
    hook = 0;
    ending = 0;
    world.forgetBody(body.getId());
    motion.reset();
}

void RigidCharacter3D::check(const Options& value) const {
    CharacterChecks3D::checkUp(value.up);
    CharacterChecks3D::checkSlope(value.maxSlopeAngle);
    const std::array<float, 3> sizes{value.mass, value.friction, value.gravityScale};
    if (!std::ranges::all_of(sizes, [](float each) { return std::isfinite(each) && each >= 0.0F; }) || value.mass <= 0.0F) {
        throw std::invalid_argument("The mass of a 3D rigid character must be a finite number above zero, and its friction and gravity scale finite numbers of zero or more.");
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
    options.maxSlopeAngle = value.maxSlopeAngle;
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

Body::Transform RigidCharacter3D::getTransform() const {
    requireLive();
    return motion->getTransform();
}

void RigidCharacter3D::setTransform(const Body::Transform& value) {
    requireLive();
    QueryValidator3D::checkTransform(value);
    motion->setTransform({.position = value.position, .rotation = value.rotation.getNormalized()});
    motion->findGround();
}

CharacterGround3D RigidCharacter3D::getGround() const {
    requireLive();
    return CharacterGround3D::resolve(world, motion->getGround());
}

bool RigidCharacter3D::isOnGround() const {
    return getGround().state == CharacterGround3D::State::OnGround;
}

bool RigidCharacter3D::setShape(std::shared_ptr<const CollisionShape3D> value) {
    requireLive();
    CharacterChecks3D::checkShape(world, value);
    if (!motion->setShape(value)) {
        return false;
    }

    options.shape = std::move(value);
    return true;
}

Body RigidCharacter3D::getBody() const {
    requireLive();
    return body;
}

} // namespace haylen::physics3d
