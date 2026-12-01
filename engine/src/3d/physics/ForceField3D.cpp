#include "haylen/3d/physics/ForceField3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "haylen/3d/physics/World.hpp"

namespace haylen::physics3d {

const std::array<std::pair<std::string_view, ForceField3D::Kind>, 5> ForceField3D::kKindNames{{{"radial", Kind::Radial}, {"directional", Kind::Directional}, {"vortex", Kind::Vortex}, {"wind", Kind::Wind}, {"buoyancy", Kind::Buoyancy}}};
const std::array<std::pair<std::string_view, ForceField3D::Falloff>, 3> ForceField3D::kFalloffNames{{{"none", Falloff::None}, {"linear", Falloff::Linear}, {"inverseSquare", Falloff::InverseSquare}}};

std::optional<ForceField3D::Kind> ForceField3D::kindFromName(std::string_view name) noexcept {
    const auto found = std::ranges::find(kKindNames, name, &std::pair<std::string_view, Kind>::first);
    return found != kKindNames.end() ? std::optional(found->second) : std::nullopt;
}

std::string_view ForceField3D::kindName(Kind value) noexcept {
    return std::ranges::find(kKindNames, value, &std::pair<std::string_view, Kind>::second)->first;
}

std::optional<ForceField3D::Falloff> ForceField3D::falloffFromName(std::string_view name) noexcept {
    const auto found = std::ranges::find(kFalloffNames, name, &std::pair<std::string_view, Falloff>::first);
    return found != kFalloffNames.end() ? std::optional(found->second) : std::nullopt;
}

std::string_view ForceField3D::falloffName(Falloff value) noexcept {
    return std::ranges::find(kFalloffNames, value, &std::pair<std::string_view, Falloff>::second)->first;
}

ForceField3D::ForceField3D(World& owner, const Options& settings) : world(owner), options(settings) {
    if (world.isDestroyed()) {
        throw std::logic_error("The 3D physics world was destroyed.");
    }

    check(options);
    options.rotation = options.rotation.getNormalized();
    hook = world.addStepHook(World::StepPhase::Before, [this](float deltaSeconds) { update(deltaSeconds); });
    wake();
}

ForceField3D::~ForceField3D() {
    destroy();
}

void ForceField3D::destroy() noexcept {
    world.removeStepHook(hook);
    hook = 0;
    bodyCount = 0;
}

void ForceField3D::check(const Options& value) {
    const bool sphere = std::isfinite(value.radius) && value.radius > 0.0F;
    const bool box = value.size.isFinite() && value.size.x > 0.0F && value.size.y > 0.0F && value.size.z > 0.0F;
    if (!sphere && !box) {
        throw std::invalid_argument("A 3D force field needs a positive \"radius\" for a sphere or a positive \"size\" on every axis for a box.");
    }

    if (value.kind == Kind::Buoyancy && sphere) {
        throw std::invalid_argument("A 3D force field of water needs a box, whose top face is its surface. Give it a \"size\" instead of a \"radius\".");
    }

    const float turn = value.rotation.getLength();
    if (!value.position.isFinite() || !std::isfinite(turn) || std::abs(turn - 1.0F) > 1.0e-3F) {
        throw std::invalid_argument("A 3D force field needs a finite \"position\" and a \"rotation\" of length one.");
    }

    if (!value.direction.isFinite() || value.direction.isZero() || !value.flow.isFinite() || !std::isfinite(value.strength)) {
        throw std::invalid_argument("A 3D force field needs a finite \"strength\" and \"flow\" and a finite \"direction\" that is not zero.");
    }

    const bool positive = value.linearDrag >= 0.0F && value.angularDrag >= 0.0F && value.airDrag >= 0.0F && value.density >= 0.0F && value.minDistance >= 0.0F;
    const bool finite = std::isfinite(value.linearDrag) && std::isfinite(value.angularDrag) && std::isfinite(value.airDrag) && std::isfinite(value.density) && std::isfinite(value.minDistance);
    if (!positive || !finite) {
        throw std::invalid_argument("The drags, the density and the minimum distance of a 3D force field must be finite numbers of zero or more.");
    }

    if (value.falloff == Falloff::InverseSquare && value.minDistance <= 0.0F) {
        throw std::invalid_argument("A 3D force field that fades with the inverse square of the distance needs a \"minDistance\" above zero.");
    }
}

void ForceField3D::setOptions(const Options& value) {
    check(value);
    wake();
    options = value;
    options.rotation = options.rotation.getNormalized();
    wake();
}

math::Box ForceField3D::getBounds() const {
    if (options.radius > 0.0F) {
        const math::Vec3 reach{options.radius, options.radius, options.radius};
        return {options.position - reach, options.position + reach};
    }

    const math::Vec3 half = options.size * 0.5F;
    const math::Vec3 x = options.rotation.rotate({half.x, 0.0F, 0.0F});
    const math::Vec3 y = options.rotation.rotate({0.0F, half.y, 0.0F});
    const math::Vec3 z = options.rotation.rotate({0.0F, 0.0F, half.z});
    const math::Vec3 reach{std::abs(x.x) + std::abs(y.x) + std::abs(z.x), std::abs(x.y) + std::abs(y.y) + std::abs(z.y), std::abs(x.z) + std::abs(y.z) + std::abs(z.z)};
    return {options.position - reach, options.position + reach};
}

bool ForceField3D::contains(math::Vec3 point) const {
    const math::Vec3 offset = point - options.position;
    if (options.radius > 0.0F) {
        return offset.getLength() <= options.radius;
    }

    const math::Vec3 local = options.rotation.getInverse().rotate(offset);
    const math::Vec3 half = options.size * 0.5F;
    return std::abs(local.x) <= half.x && std::abs(local.y) <= half.y && std::abs(local.z) <= half.z;
}

// A linear fade reaches zero at the radius of a sphere, or at the corners of a box.
float ForceField3D::fade(float distance) const {
    switch (options.falloff) {
    case Falloff::None:
        return 1.0F;
    case Falloff::Linear: {
        const float reach = options.radius > 0.0F ? options.radius : (options.size * 0.5F).getLength();
        return std::max(0.0F, 1.0F - distance / reach);
    }
    case Falloff::InverseSquare:
        break;
    }

    const float ratio = options.minDistance / std::max(distance, options.minDistance);
    return ratio * ratio;
}

math::Vec3 ForceField3D::getPush(const Body& body, math::Vec3 center) const {
    const math::Vec3 offset = center - options.position;
    const float distance = offset.getLength();
    const math::Vec3 axis = options.rotation.rotate(options.direction.getNormalized());
    switch (options.kind) {
    case Kind::Radial:
        return distance > 0.0F ? offset * (-options.strength * fade(distance) / distance) : math::Vec3{};
    case Kind::Directional:
        return axis * (options.strength * fade(distance));
    case Kind::Vortex: {
        const math::Vec3 around = math::Vec3::cross(axis, offset);
        const float length = around.getLength();
        return length > 0.0F ? around * (options.strength * fade(distance) / length) : math::Vec3{};
    }
    case Kind::Wind:
    case Kind::Buoyancy:
        break;
    }

    const math::Vec3 air = axis * options.strength;
    return (air - body.getVelocityAt(center)) * (options.airDrag * fade(distance));
}

void ForceField3D::actOn(Body& body, float deltaSeconds) {
    if (options.kind == Kind::Buoyancy) {
        const math::Vec3 up = options.rotation.rotate({0.0F, 1.0F, 0.0F});
        const float volume = body.getShape()->getVolume();
        const float bodyDensity = volume > 0.0F ? body.getMass() / volume : 0.0F;
        const float buoyancy = bodyDensity > 0.0F ? options.density / bodyDensity : 0.0F;
        const Body::Water water{.surface = options.position + up * (options.size.y * 0.5F), .normal = up, .buoyancy = buoyancy, .linearDrag = options.linearDrag, .angularDrag = options.angularDrag, .flow = options.flow};
        bodyCount += body.applyBuoyancy(water, deltaSeconds, false) ? 1U : 0U;
        return;
    }

    const math::Vec3 center = body.getWorldCenter();
    const float mass = body.getMass();
    const math::Vec3 push = getPush(body, center);
    math::Vec3 force = options.acceleration ? push * mass : push;
    if (options.replaceGravity) {
        force = force - world.getGravity() * (body.getGravityScale() * mass);
    }

    if (!force.isZero()) {
        body.applyForce(force, std::nullopt, false);
    }

    if (options.linearDrag > 0.0F) {
        body.setLinearVelocity(body.getLinearVelocity() * std::max(0.0F, 1.0F - options.linearDrag * deltaSeconds));
    }

    if (options.angularDrag > 0.0F) {
        body.setAngularVelocity(body.getAngularVelocity() * std::max(0.0F, 1.0F - options.angularDrag * deltaSeconds));
    }

    ++bodyCount;
}

// The water floats every body whose bounds reach its box, and the other fields act on the bodies whose center of mass lies in their area.
void ForceField3D::update(float deltaSeconds) {
    bodyCount = 0;
    if (!options.enabled || deltaSeconds <= 0.0F) {
        return;
    }

    world.queryBox(getBounds(), nearby, {.mask = options.mask});
    for (Body& body : nearby) {
        if (body.getType() != Body::Type::Dynamic || !body.isAwake()) {
            continue;
        }

        if (options.kind == Kind::Buoyancy || contains(body.getWorldCenter())) {
            actOn(body, deltaSeconds);
        }
    }

    if (options.kind == Kind::Wind) {
        blow(deltaSeconds);
    }
}

// A soft body catches the wind while the center of its bounds lies in the area, faded by its distance from the center of the field.
void ForceField3D::blow(float deltaSeconds) {
    world.querySoftBodies(getBounds(), nearbySoft, options.mask);
    const math::Vec3 air = options.rotation.rotate(options.direction.getNormalized()) * options.strength;
    for (SoftBody3D& softBody : nearbySoft) {
        const math::Vec3 center = softBody.getBounds().getCenter();
        if (!softBody.isAwake() || !contains(center)) {
            continue;
        }

        softBody.applyWind(air, options.airDrag * fade((center - options.position).getLength()), options.acceleration, deltaSeconds);
        ++bodyCount;
    }
}

void ForceField3D::wake() {
    world.queryBox(getBounds(), nearby, {.mask = options.mask});
    for (Body& body : nearby) {
        if (body.getType() == Body::Type::Dynamic) {
            body.setAwake(true);
        }
    }

    if (options.kind != Kind::Wind) {
        return;
    }

    world.querySoftBodies(getBounds(), nearbySoft, options.mask);
    for (SoftBody3D& softBody : nearbySoft) {
        softBody.setAwake(true);
    }
}

} // namespace haylen::physics3d
