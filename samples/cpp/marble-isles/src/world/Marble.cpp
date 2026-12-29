#include "world/Marble.hpp"

#include <algorithm>
#include <array>

#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/math/Quat.hpp"

namespace marble {

using haylen::graphics3d::Material3D;
using haylen::graphics3d::Mesh3D;
using haylen::graphics3d::Primitives3D;
using haylen::math::Color;
using haylen::math::Mat4;
using haylen::math::Quat;
using haylen::math::Vec2;
using haylen::math::Vec3;
using haylen::physics3d::Body3D;
using haylen::physics3d::CollisionShape3D;

Marble::Marble(Stage& owner, Vec3 start, const CourseLook& look) : stage(owner), shownPosition(start) {
    Body3D::Options options;
    options.shape = stage.makeShape(CollisionShape3D::Sphere{.radius = kRadius});
    options.position = start;
    options.motionQuality = Body3D::MotionQuality::LinearCast;
    options.mass = 1.0F;
    options.angularDamping = 0.8F;
    options.maxAngularSpeed = 70.0F;
    options.friction = 1.0F;
    options.frictionCombine = Body3D::CombineRule::Multiply;
    options.restitution = 0.12F;
    options.sleepEnabled = false;
    options.filter = {.category = stage.getCategory("marble"), .mask = stage.getCategory("world")};
    body = stage.getPhysics().addBody(options);

    Material3D material = Material3D::create({.shader = stage.loadShader("marble")});
    material.set("marble_glass", Color::fromHex(0xFF1E86E0U).getLinear());
    material.set("marble_first", Color::fromHex(0xFFFFC93CU).getLinear());
    material.set("marble_second", Color::fromHex(0xFFFFFFFFU).getLinear());
    material.set("marble_third", Color::fromHex(0xFFF0473EU).getLinear());
    material.set("marble_sun", std::array{-look.sun.direction.x, -look.sun.direction.y, -look.sun.direction.z, 0.60F});
    const Mesh3D ball = Mesh3D::create(stage.getEngine().getGraphics(), Primitives3D::sphere({.radius = kRadius, .widthSegments = 28, .heightSegments = 16, .tangents = false}));
    glass = stage.getView()->add({.mesh = ball, .materials = {material}, .transform = Mat4::compose(start, Quat::identity(), {1.0F, 1.0F, 1.0F})});
}

void Marble::steer(Vec2 direction, float seconds) {
    feelGround(seconds);
    const Vec3 wish{direction.x, 0.0F, direction.y};
    const float strength = std::min(wish.getLength(), 1.0F);
    if (strength < 0.05F) {
        return;
    }

    // Steering adds speed along the wish until the marble has it, and takes away what runs across it, so a curve feels tight.
    const Vec3 along = wish.getNormalized();
    const Vec3 velocity = body.getLinearVelocity() - groundVelocity;
    const Vec3 level{velocity.x, 0.0F, velocity.z};
    const float ahead = Vec3::dot(level, along);
    const float missing = std::clamp(1.0F - ahead / (kSpeed * strength), 0.0F, 1.6F);
    const Vec3 across = level - along * ahead;
    const Vec3 change = along * (kPace * missing) - across * kGrip;

    if (grounded) {
        body.setAngularVelocity(body.getAngularVelocity() + Vec3::cross(Vec3::up(), change) * (seconds / kRadius));
    }
    body.applyForce(change * (grounded ? 0.15F : kAirShare));
}

void Marble::feelGround(float seconds) {
    const haylen::math::Ray3D down{getPosition(), {0.0F, -1.0F, 0.0F}, kRadius + 0.10F};
    const auto ground = stage.getPhysics().raycast(down, {.mask = stage.getCategory("world")});
    const bool wasGrounded = grounded;
    grounded = ground.has_value();
    sinceGround = grounded ? 0.0F : sinceGround + seconds;

    if (!grounded || ground->body.getType() != Body3D::Type::Kinematic) {
        groundVelocity = {};
        return;
    }

    const Vec3 before = groundVelocity;
    groundVelocity = ground->body.getLinearVelocity();
    if (wasGrounded) {
        body.setLinearVelocity(body.getLinearVelocity() + groundVelocity - before);
    }
}

bool Marble::hop() {
    if (sinceGround > kLateHop) {
        return false;
    }

    Vec3 velocity = body.getLinearVelocity();
    velocity.y = std::max(velocity.y, 0.0F) + kHopSpeed;
    push(velocity);
    sinceGround = kLateHop + 1.0F;
    return true;
}

void Marble::push(Vec3 velocity) {
    body.setLinearVelocity(velocity);
}

void Marble::place(Vec3 position) {
    body.setPosition(position);
    body.setLinearVelocity({});
    body.setAngularVelocity({});
    shownPosition = position;
}

void Marble::setFrozen(bool value) {
    body.setEnabled(!value);
}

void Marble::setVisible(bool value) {
    stage.getView()->setVisible(glass, value);
}

void Marble::update(float blend) {
    if (!body.isEnabled()) {
        return;
    }

    const Body3D::Transform shown = stage.getPhysics().getInterpolatedTransform(body, blend);
    shownPosition = shown.position;
    stage.getView()->setTransform(glass, Mat4::compose(shown.position, shown.rotation, {1.0F, 1.0F, 1.0F}));
}

Vec3 Marble::getPosition() const {
    return body.getPosition();
}

Vec3 Marble::getVelocity() const {
    return body.isEnabled() ? body.getLinearVelocity() : Vec3{};
}

} // namespace marble
