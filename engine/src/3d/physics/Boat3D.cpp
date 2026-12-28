#include "haylen/3d/physics/Boat3D.hpp"

#include <array>
#include <cmath>
#include <stdexcept>

#include "3d/physics/VehicleHelper3D.hpp"
#include "haylen/3d/physics/ForceField3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/physics/StateBytes.hpp"

namespace haylen::physics3d {

Boat3D::Boat3D(PhysicsWorld3D& owner, const ForceField3D& field, const Options& settings) : world(owner), water(field), options(settings) {
    if (world.isDestroyed()) {
        throw std::logic_error("The 3D physics world was destroyed.");
    }

    check();
    hook = world.addStepHook(PhysicsWorld3D::StepPhase::Before, [this](float deltaSeconds) { update(deltaSeconds); });
    world.addHelper(*this);
}

Boat3D::~Boat3D() {
    destroy();
}

void Boat3D::destroy() noexcept {
    destroyed = true;
    world.removeHelper(*this);
    hook.disconnect();
    inWater = false;
}

void Boat3D::check() const {
    const Body3D& body = options.body;
    if (body.getWorldKey() != world.getKey() || !body.isValid() || body.getType() != Body3D::Type::Dynamic) {
        throw std::invalid_argument("A 3D boat needs the option \"body\", a live dynamic body of its world.");
    }

    if (&water.getWorld() != &world || water.getOptions().kind != ForceField3D::Kind::Buoyancy) {
        throw std::invalid_argument("A 3D boat floats on water, a force field of the kind \"buoyancy\" of its world.");
    }

    const float square = math::Vec3::dot(options.forward, options.up);
    if (!VehicleHelper3D::isUnit(options.forward) || !VehicleHelper3D::isUnit(options.up) || std::abs(square) > 1.0e-3F) {
        throw std::invalid_argument("The \"forward\" and \"up\" directions of a 3D boat must be vectors of length one at a right angle.");
    }

    const std::array<float, 5> amounts{options.maxThrust, options.maxRudderAngle, options.forwardDrag, options.sideDrag, options.turnDrag};
    if (!options.thrustPoint.isFinite() || !VehicleHelper3D::isNonNegative(amounts)) {
        throw std::invalid_argument("A 3D boat needs a finite \"thrustPoint\" and a \"maxThrust\", a \"maxRudderAngle\" and drags of zero or more.");
    }
}

void Boat3D::requireLive() const {
    if (destroyed) {
        throw std::logic_error("The 3D boat was destroyed.");
    }
}

Boat3D::Input Boat3D::getInput() const {
    requireLive();
    return input;
}

void Boat3D::setInput(const Input& value) {
    requireLive();
    const auto within = [](float each) { return std::isfinite(each) && each >= -1.0F && each <= 1.0F; };
    if (!within(value.forward) || !within(value.right)) {
        throw std::invalid_argument("The \"forward\" and \"right\" inputs of a 3D boat go from -1 to 1.");
    }

    input = value;
    if (input.forward != 0.0F && options.body.isValid()) {
        options.body.setAwake(true);
    }
}

// The lowest corner of the bounds of the body along the up direction of the water stands for the keel.
bool Boat3D::touchesWater(math::Vec3 surfaceUp) const {
    const math::Box3D bounds = options.body.getBounds();
    const math::Vec3 keel{surfaceUp.x >= 0.0F ? bounds.min.x : bounds.max.x, surfaceUp.y >= 0.0F ? bounds.min.y : bounds.max.y, surfaceUp.z >= 0.0F ? bounds.min.z : bounds.max.z};
    return water.contains(keel);
}

// The water takes away a share of the speed of the hull through it, more across the hull than along it, and a share of its turn.
void Boat3D::drag(math::Vec3 forward, math::Vec3 up, float deltaSeconds) {
    Body3D& body = options.body;
    const math::Vec3 flow = water.getCurrent(body.getWorldCenter());
    const math::Vec3 side = math::Vec3::cross(forward, up);
    const math::Vec3 through = body.getLinearVelocity() - flow;
    const float along = math::Vec3::dot(through, forward) * math::Math::dampFactor(options.forwardDrag, deltaSeconds);
    const float across = math::Vec3::dot(through, side) * math::Math::dampFactor(options.sideDrag, deltaSeconds);
    body.setLinearVelocity(body.getLinearVelocity() - forward * along - side * across);

    const math::Vec3 turn = body.getAngularVelocity();
    const float around = math::Vec3::dot(turn, up) * math::Math::dampFactor(options.turnDrag, deltaSeconds);
    body.setAngularVelocity(turn - up * around);
}

// The rudder turns the push of the propeller away from the side it steers to, so a propeller behind the center of mass turns the bow toward that side.
void Boat3D::push(math::Vec3 forward, math::Vec3 up) {
    Body3D& body = options.body;
    const math::Vec3 propeller = body.getTransform().position + body.getRotation().rotate(options.thrustPoint);
    if (input.forward == 0.0F || !water.contains(propeller)) {
        return;
    }

    const math::Quat rudder = math::Quat::fromAxisAngle(up, input.right * options.maxRudderAngle);
    const math::Vec3 direction = rudder.rotate(forward);
    body.applyForce(direction * (input.forward * options.maxThrust), propeller);
}

// A boat that sleeps in still water stays asleep, so only its contact with the water is read.
void Boat3D::update(float deltaSeconds) {
    inWater = false;
    Body3D& body = options.body;
    const bool floats = water.isValid() && water.getOptions().kind == ForceField3D::Kind::Buoyancy && water.getOptions().enabled;
    if (deltaSeconds <= 0.0F || !floats || !body.isValid() || !body.isEnabled() || body.getType() != Body3D::Type::Dynamic) {
        return;
    }

    const math::Vec3 surfaceUp = water.getOptions().rotation.rotate({0.0F, 1.0F, 0.0F});
    inWater = touchesWater(surfaceUp);
    if (!inWater || !body.isAwake()) {
        return;
    }

    const math::Quat rotation = body.getRotation();
    const math::Vec3 forward = rotation.rotate(options.forward);
    const math::Vec3 up = rotation.rotate(options.up);
    drag(forward, up, deltaSeconds);
    push(forward, up);
}

void Boat3D::saveState(WorldState3D::Writer& state) const {
    state.write(input);
    state.write(inWater);
}

bool Boat3D::restoreState(WorldState3D::Reader& state) {
    return state.read(input) && state.read(inWater);
}

void Boat3D::hashLayout(core::Fnv1a<std::uint64_t>& hash) const {
    hash.mix(kStateKind);
}

void Boat3D::hashState(core::Fnv1a<std::uint64_t>& hash) const {
    physics::StateBytes::mix(hash, {input.forward, input.right});
    hash.mix(inWater ? 1U : 0U);
}

} // namespace haylen::physics3d
