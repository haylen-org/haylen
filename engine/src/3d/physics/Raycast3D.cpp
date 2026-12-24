#include "haylen/3d/physics/Raycast3D.hpp"

#include <cmath>
#include <stdexcept>
#include <utility>

#include "3d/physics/CastBodies3D.hpp"
#include "3d/physics/QueryValidator3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"

namespace haylen::physics3d {

Raycast3D::Raycast3D(PhysicsWorld3D& owner, Options settings) : world(owner), options(std::move(settings)) {
    if (world.isDestroyed()) {
        throw std::logic_error("The 3D physics world was destroyed.");
    }

    QueryValidator3D::checkPoint("origin", options.origin);
    checkDirection(options.direction);
    checkLength(options.length);
    options.direction = options.direction.getNormalized();
    CastBodies3D::check(world, "ray cast", options.body, options.ignore);
    CastBodies3D::collect(options.body, options.ignore, skipped);
    hook = world.addStepHook(PhysicsWorld3D::StepPhase::After, [this](float) { step(); });
    originHook = world.addOriginHook([this](math::Vec3 offset) { shift(offset); });
}

Raycast3D::~Raycast3D() {
    destroy();
}

void Raycast3D::destroy() noexcept {
    destroyed = true;
    hook.disconnect();
    originHook.disconnect();
    hit.reset();
}

void Raycast3D::checkDirection(math::Vec3 value) {
    if (!value.isFinite() || value.isZero()) {
        throw std::invalid_argument("The direction of a ray cast must be a vector of finite numbers that is not zero.");
    }
}

void Raycast3D::checkLength(float value) {
    if (std::isnan(value) || value < 0.0F) {
        throw std::invalid_argument("The length of a ray cast must be a number of zero or more, or \"math.huge\" for a ray without end.");
    }
}

math::Ray3D Raycast3D::getRay() const {
    if (!options.body) {
        return {.origin = options.origin, .direction = options.direction, .length = options.length};
    }

    if (!options.body->isValid()) {
        throw std::logic_error("The body that a ray cast moves with was destroyed. Destroy the ray cast with its body.");
    }

    const Body3D::Transform transform = options.body->getTransform();
    return {.origin = transform.position + transform.rotation.rotate(options.origin), .direction = transform.rotation.rotate(options.direction), .length = options.length};
}

void Raycast3D::update() {
    if (destroyed) {
        throw std::logic_error("The ray cast was destroyed.");
    }

    if (!options.enabled) {
        hit.reset();
        return;
    }

    const math::Ray3D ray = getRay();
    CastBodies3D::dropGone(options.ignore, skipped);
    hit = world.raycast(ray, {.mask = options.mask, .sensors = options.sensors, .ignore = skipped});
}

// The body may end in another hook of the step, such as a crate that shatters, and the cast then hits nothing until the app destroys it.
void Raycast3D::step() {
    if (options.body && !options.body->isValid()) {
        hit.reset();
        return;
    }

    update();
}

void Raycast3D::setEnabled(bool value) {
    options.enabled = value;
    if (!value) {
        hit.reset();
    }
}

void Raycast3D::setOrigin(math::Vec3 value) {
    QueryValidator3D::checkPoint("origin", value);
    options.origin = value;
}

void Raycast3D::setDirection(math::Vec3 value) {
    checkDirection(value);
    options.direction = value.getNormalized();
}

void Raycast3D::setLength(float value) {
    checkLength(value);
    options.length = value;
}

void Raycast3D::setMask(std::uint32_t value) {
    options.mask = value;
}

void Raycast3D::setSensors(bool value) {
    options.sensors = value;
}

void Raycast3D::setIgnore(std::vector<Body3D> value) {
    CastBodies3D::check(world, "ray cast", options.body, value);
    options.ignore = std::move(value);
    CastBodies3D::collect(options.body, options.ignore, skipped);
}

// A ray without a body casts from a point of the world, which moves with its origin, as the point of its last hit does.
void Raycast3D::shift(math::Vec3 offset) {
    if (!options.body) {
        options.origin -= offset;
    }

    if (hit) {
        hit->hit.point -= offset;
    }
}

} // namespace haylen::physics3d
