#include "haylen/3d/physics/ShapeCast3D.hpp"

#include <stdexcept>
#include <utility>

#include "3d/physics/CastBodies3D.hpp"
#include "3d/physics/QueryValidator3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"

namespace haylen::physics3d {

ShapeCast3D::ShapeCast3D(PhysicsWorld3D& owner, Options settings) : world(owner), options(std::move(settings)) {
    if (world.isDestroyed()) {
        throw std::logic_error("The 3D physics world was destroyed.");
    }

    checkShape(options.shape);
    QueryValidator3D::checkTransform({.position = options.position, .rotation = options.rotation});
    QueryValidator3D::checkMotion(options.motion);
    options.rotation = options.rotation.getNormalized();
    CastBodies3D::check(world, "shape cast", options.body, options.ignore);
    CastBodies3D::collect(options.body, options.ignore, skipped);
    hook = world.addStepHook(PhysicsWorld3D::StepPhase::After, [this](float) { step(); });
    originHook = world.addOriginHook([this](math::Vec3 offset) { shift(offset); });
}

ShapeCast3D::~ShapeCast3D() {
    destroy();
}

void ShapeCast3D::destroy() noexcept {
    destroyed = true;
    hook.disconnect();
    originHook.disconnect();
    hit.reset();
}

void ShapeCast3D::checkShape(const std::shared_ptr<const CollisionShape3D>& value) const {
    if (value == nullptr) {
        throw std::invalid_argument("A shape cast needs a shape.");
    }

    QueryValidator3D::checkShape(*value, world.getBackendName());
}

void ShapeCast3D::update() {
    if (destroyed) {
        throw std::logic_error("The shape cast was destroyed.");
    }

    if (!options.enabled) {
        hit.reset();
        return;
    }

    Body3D::Transform start{.position = options.position, .rotation = options.rotation};
    math::Vec3 motion = options.motion;
    if (options.body) {
        if (!options.body->isValid()) {
            throw std::logic_error("The body that a shape cast moves with was destroyed. Destroy the shape cast with its body.");
        }

        const Body3D::Transform transform = options.body->getTransform();
        start = {.position = transform.position + transform.rotation.rotate(options.position), .rotation = transform.rotation * options.rotation};
        motion = transform.rotation.rotate(options.motion);
    }

    CastBodies3D::dropGone(options.ignore, skipped);
    hit = world.castShape(*options.shape, start, motion, {.mask = options.mask, .sensors = options.sensors, .ignore = skipped});
}

// The body may end in another hook of the step, such as a crate that shatters, and the cast then hits nothing until the app destroys it.
void ShapeCast3D::step() {
    if (options.body && !options.body->isValid()) {
        hit.reset();
        return;
    }

    update();
}

void ShapeCast3D::setEnabled(bool value) {
    options.enabled = value;
    if (!value) {
        hit.reset();
    }
}

void ShapeCast3D::setShape(std::shared_ptr<const CollisionShape3D> value) {
    checkShape(value);
    options.shape = std::move(value);
}

void ShapeCast3D::setPosition(math::Vec3 value) {
    QueryValidator3D::checkPoint("position", value);
    options.position = value;
}

void ShapeCast3D::setRotation(const math::Quat& value) {
    QueryValidator3D::checkTransform({.position = options.position, .rotation = value});
    options.rotation = value.getNormalized();
}

void ShapeCast3D::setMotion(math::Vec3 value) {
    QueryValidator3D::checkMotion(value);
    options.motion = value;
}

void ShapeCast3D::setMask(std::uint32_t value) {
    options.mask = value;
}

void ShapeCast3D::setSensors(bool value) {
    options.sensors = value;
}

void ShapeCast3D::setIgnore(std::vector<Body3D> value) {
    CastBodies3D::check(world, "shape cast", options.body, value);
    options.ignore = std::move(value);
    CastBodies3D::collect(options.body, options.ignore, skipped);
}

// A cast without a body starts from a point of the world, which moves with its origin, as the point of its last hit does.
void ShapeCast3D::shift(math::Vec3 offset) {
    if (!options.body) {
        options.position -= offset;
    }

    if (hit) {
        hit->hit.point -= offset;
    }
}

} // namespace haylen::physics3d
