#include "haylen/2d/physics/RigidCharacter2D.hpp"

#include <algorithm>
#include <cmath>
#include <span>
#include <stdexcept>
#include <utility>
#include <variant>
#include <vector>

#include "2d/physics/ValueValidator2D.hpp"
#include "haylen/2d/physics/ContactEvent2D.hpp"
#include "haylen/2d/physics/PhysicsQueryFilter2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/physics/StateBytes.hpp"

namespace haylen::physics2d {

void RigidCharacter2D::describe(core::TypeBuilder<RigidCharacter2D>& type) {
    const core::TypeDescriptor::Flags kept{.serialize = true, .animate = true, .inspect = true};
    type.name("RigidCharacter2D");
    type.validity<&RigidCharacter2D::isValid>();
    type.property<&RigidCharacter2D::getPosition, &RigidCharacter2D::setPosition>("position", {.flags = kept});
    type.property<&RigidCharacter2D::getVelocity, &RigidCharacter2D::setVelocity>("velocity", {.flags = kept});
    type.property<&RigidCharacter2D::isOnGround>("onGround", {.flags = {.inspect = true}});
}

RigidCharacter2D::RigidCharacter2D(PhysicsWorld2D& owner, const Options& settings) : world(owner) {
    checkShape(settings.shape);
    const bool sizes = std::isfinite(settings.mass) && std::isfinite(settings.friction) && std::isfinite(settings.gravityScale);
    if (!sizes || settings.mass <= 0.0F || settings.friction < 0.0F || settings.gravityScale < 0.0F) {
        throw std::invalid_argument("The mass of a 2D rigid character must be a finite number above zero, and its friction and gravity scale finite numbers of zero or more.");
    }

    setMaxSlopeAngle(settings.maxSlopeAngle);
    body = world.addBody({.type = Body2D::Type::Dynamic, .shape = settings.shape, .material = {.friction = settings.friction}, .filter = settings.filter, .position = settings.position, .gravityScale = settings.gravityScale, .locks = {.rotation = true}});
    body.setMass(settings.mass);
    ending = world.addDestroyHook([this] { destroy(); });
    world.addHelper(*this);
    world.rigidCharacters.push_back(this);
}

RigidCharacter2D::~RigidCharacter2D() {
    destroy();
}

void RigidCharacter2D::destroy() {
    if (lifetime.isEnded()) {
        return;
    }

    // Ending the lifetime may let go of the last share of the character, which stays until the call ends.
    const std::shared_ptr<RigidCharacter2D> held = weak_from_this().lock();
    std::erase(world.rigidCharacters, this);
    world.removeHelper(*this);
    ending.disconnect();
    body.destroy();
    lifetime.end();
}

void RigidCharacter2D::checkShape(const std::shared_ptr<const CollisionShape2D>& value) {
    using Kind = CollisionShape2D::Kind;
    if (value == nullptr || value->getKind() == Kind::Segment || value->getKind() == Kind::Chain) {
        throw std::invalid_argument("A 2D rigid character needs a shape with an area, such as a capsule.");
    }
}

Body2D RigidCharacter2D::requireBody() const {
    if (!body.isValid()) {
        throw std::logic_error("The 2D rigid character was destroyed.");
    }

    return body;
}

math::Vec2 RigidCharacter2D::getVelocity() const {
    return requireBody().getLinearVelocity();
}

void RigidCharacter2D::setVelocity(math::Vec2 value) {
    requireBody().setLinearVelocity(value);
}

math::Vec2 RigidCharacter2D::getPosition() const {
    return requireBody().getPosition();
}

void RigidCharacter2D::setPosition(math::Vec2 value) {
    requireBody().setPosition(value);
}

// The contacts of a body read from the body toward what it touches, so the ground faces the character against their normal, and the contact that faces up the most is the ground.
CharacterGround2D RigidCharacter2D::getGround() const {
    CharacterGround2D ground;
    if (!body.isValid()) {
        return ground;
    }

    const float level = math::Math::cos(maxSlopeAngle);
    float steepest = 0.0F;
    for (const ContactEvent2D& contact : body.getContacts()) {
        const float up = contact.normal.y;
        if (contact.pointCount == 0 || up <= steepest) {
            continue;
        }

        steepest = up;
        const math::Vec2 middle = getStandingPoint(contact);
        ground.state = up >= level ? CharacterGround2D::State::OnGround : CharacterGround2D::State::OnSteepGround;
        ground.position = middle;
        ground.normal = -contact.normal;
        ground.velocity = contact.second.getVelocityAt(middle);
        ground.body = contact.second;
    }

    return ground;
}

// A long side near the ground gives a point at each of its ends, also at the end that is far from it, so only the points that touch count.
math::Vec2 RigidCharacter2D::getStandingPoint(const ContactEvent2D& contact) const {
    const std::span<const ContactPoint2D> points = contact.getPoints();
    const float closest = std::ranges::min(points, {}, &ContactPoint2D::separation).separation;
    const float reach = closest + kTouchMargin * world.getPixelsPerMeter();
    math::Vec2 sum{};
    float count = 0.0F;
    for (const ContactPoint2D& point : points) {
        if (point.separation <= reach) {
            sum += point.point;
            count += 1.0F;
        }
    }

    return sum / count;
}

bool RigidCharacter2D::isOnGround() const {
    return getGround().state == CharacterGround2D::State::OnGround;
}

bool RigidCharacter2D::switchShape(std::shared_ptr<const CollisionShape2D> value) {
    Body2D changed = requireBody();
    checkShape(value);
    const std::shared_ptr<const CollisionShape2D> inner = shrink(*value, kTouchMargin * world.getPixelsPerMeter());
    std::vector<Body2D> met;
    world.overlapShape(*inner, {.position = changed.getPosition(), .rotation = changed.getRotation()}, met, {.mask = changed.getFilter().mask, .ignore = {&changed, 1}});
    if (!met.empty()) {
        return false;
    }

    const float mass = changed.getMass();
    changed.setShape(std::move(value));
    changed.setMass(mass);
    return true;
}

std::shared_ptr<const CollisionShape2D> RigidCharacter2D::getShape() const {
    return requireBody().getShape();
}

void RigidCharacter2D::setMaxSlopeAngle(float value) {
    if (!(value >= 0.0F && value < math::Math::kHalfPi)) {
        throw std::invalid_argument("A character needs a slope of zero or more and below half pi radians.");
    }

    maxSlopeAngle = value;
}

std::shared_ptr<const CollisionShape2D> RigidCharacter2D::shrink(const CollisionShape2D& shape, float margin) {
    const auto less = [margin](float size) { return std::max(size - margin, size * 0.5F); };
    CollisionShape2D::Geometry geometry = shape.getGeometry();
    if (auto* circle = std::get_if<CollisionShape2D::Circle>(&geometry)) {
        circle->radius = less(circle->radius);
    } else if (auto* box = std::get_if<CollisionShape2D::Box>(&geometry)) {
        box->size = {less(box->size.x * 0.5F) * 2.0F, less(box->size.y * 0.5F) * 2.0F};
    } else if (auto* capsule = std::get_if<CollisionShape2D::Capsule>(&geometry)) {
        capsule->radius = less(capsule->radius);
    } else if (auto* polygon = std::get_if<CollisionShape2D::Polygon>(&geometry)) {
        const math::Vec2 middle = math::Geometry2D::centroid(polygon->points);
        for (math::Vec2& point : polygon->points) {
            const float reach = math::Vec2::distance(point, middle);
            point = reach > 0.0F ? middle + (point - middle) * (less(reach) / reach) : point;
        }
    } else if (auto* compound = std::get_if<CollisionShape2D::Compound>(&geometry)) {
        for (CollisionShape2D::Child& child : compound->children) {
            child.shape = shrink(*child.shape, margin);
        }
    }

    return CollisionShape2D::make(std::move(geometry));
}

void RigidCharacter2D::saveState(std::vector<std::byte>& bytes) const {
    physics::StateBytes::write(bytes, maxSlopeAngle);
}

bool RigidCharacter2D::restoreState(std::span<const std::byte>& bytes) {
    return physics::StateBytes::read(bytes, maxSlopeAngle);
}

void RigidCharacter2D::hashLayout(core::Fnv1a<std::uint64_t>& hash) const {
    hash.mix(kStateKind);
}

void RigidCharacter2D::hashState(core::Fnv1a<std::uint64_t>& hash) const {
    physics::StateBytes::mix(hash, {maxSlopeAngle});
}

} // namespace haylen::physics2d
