#include "haylen/3d/physics/ForceField3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <span>
#include <stdexcept>
#include <utility>

#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/physics/StateBytes.hpp"

namespace haylen::physics3d {

ForceField3D::ForceField3D(PhysicsWorld3D& owner, const Options& settings) : world(owner), options(settings) {
    if (world.isDestroyed()) {
        throw std::logic_error("The 3D physics world was destroyed.");
    }

    check(options);
    world.requireCapability(world.getCapabilities().shapeQueries, Simulation3DClient::kWithoutShapeQueries);
    world.requireCapability(world.getCapabilities().buoyancy || options.kind != Kind::Buoyancy, Simulation3DClient::kWithoutBuoyancy);
    options.rotation = options.rotation.getNormalized();
    hook = world.addStepHook(PhysicsWorld3D::StepPhase::Before, [this](float deltaSeconds) { update(deltaSeconds); });
    originHook = world.addOriginHook([this](math::Vec3 offset) { shift(offset); });
    world.addHelper(*this);
    wake();
}

ForceField3D::~ForceField3D() {
    destroy();
}

// The bodies that sleep in the field rest on what it does to them, such as a crate that floats in water, so they wake and fall once it goes.
void ForceField3D::destroy() noexcept {
    if (destroyed) {
        return;
    }

    if (!world.isDestroyed()) {
        wake();
    }

    destroyed = true;
    world.removeHelper(*this);
    hook.disconnect();
    originHook.disconnect();
    bodyCount = 0;
}

void ForceField3D::check(const Options& value) const {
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

    const bool mapped = !value.flowMap.empty() || value.flowMapColumns != 0;
    const bool rows = value.flowMapColumns > 0 && value.flowMap.size() % static_cast<std::size_t>(value.flowMapColumns) == 0 && !value.flowMap.empty();
    const bool flowing = std::ranges::all_of(value.flowMap, [](math::Vec2 each) { return std::isfinite(each.x) && std::isfinite(each.y); });
    if (mapped && (!rows || !flowing)) {
        throw std::invalid_argument("The flow map of a 3D force field holds finite velocities that fill rows of \"flowMapColumns\" each.");
    }

    for (const Exclusion& exclusion : value.exclusions) {
        const bool sized = exclusion.size.isFinite() && exclusion.size.x > 0.0F && exclusion.size.y > 0.0F && exclusion.size.z > 0.0F;
        const float length = exclusion.rotation.getLength();
        if (!sized || !exclusion.position.isFinite() || !std::isfinite(length) || std::abs(length - 1.0F) > 1.0e-3F) {
            throw std::invalid_argument("An exclusion of a 3D force field needs a finite position, a rotation of length one and a size above zero on every axis.");
        }

        if (exclusion.body && (exclusion.body->getWorld() != &world || !exclusion.body->isValid())) {
            throw std::invalid_argument("An exclusion of a 3D force field moves with a live body of its own world.");
        }
    }
}

void ForceField3D::setTime(double value) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The time of a 3D force field must be a finite number.");
    }

    time = value;
}

// The velocities of the flow map lie on a grid over the top face of the box, and a point between them takes the four nearest by their distance.
math::Vec3 ForceField3D::sampleFlowMap(math::Vec3 local) const {
    if (options.flowMap.empty()) {
        return {};
    }

    const auto columns = static_cast<std::size_t>(options.flowMapColumns);
    const std::size_t rows = options.flowMap.size() / columns;
    const float u = std::clamp((local.x / options.size.x + 0.5F) * static_cast<float>(columns - 1), 0.0F, static_cast<float>(columns - 1));
    const float v = std::clamp((local.z / options.size.z + 0.5F) * static_cast<float>(rows - 1), 0.0F, static_cast<float>(rows - 1));
    const auto column = std::min(static_cast<std::size_t>(u), columns > 1 ? columns - 2 : 0);
    const auto row = std::min(static_cast<std::size_t>(v), rows > 1 ? rows - 2 : 0);
    const std::size_t right = std::min(column + 1, columns - 1);
    const std::size_t below = std::min(row + 1, rows - 1);
    const float across = u - static_cast<float>(column);
    const float down = v - static_cast<float>(row);
    const math::Vec2 top = math::Vec2::lerp(options.flowMap[row * columns + column], options.flowMap[row * columns + right], across);
    const math::Vec2 bottom = math::Vec2::lerp(options.flowMap[below * columns + column], options.flowMap[below * columns + right], across);
    const math::Vec2 flow = math::Vec2::lerp(top, bottom, down);
    return {flow.x, 0.0F, flow.y};
}

math::Vec3 ForceField3D::getCurrent(math::Vec3 point) const {
    const math::Vec3 local = options.rotation.getInverse().rotate(point - options.position);
    return options.flow + options.rotation.rotate(sampleFlowMap(local));
}

ForceField3D::Surface ForceField3D::getSurface(math::Vec3 point) const {
    const math::Quat inverse = options.rotation.getInverse();
    const math::Vec3 local = inverse.rotate(point - options.position);
    const float top = options.size.y * 0.5F;
    const math::GerstnerWaves3D::Sample wave = options.waves.sample({local.x, local.z}, time);
    const math::Vec3 surface{local.x, top + wave.height, local.z};
    const math::Vec3 velocity = wave.velocity + sampleFlowMap(local);
    return {.point = options.position + options.rotation.rotate(surface), .normal = options.rotation.rotate(wave.normal), .velocity = options.flow + options.rotation.rotate(velocity)};
}

math::Obb3D ForceField3D::placeExclusion(const Exclusion& exclusion) {
    const math::Vec3 half = exclusion.size * 0.5F;
    if (!exclusion.body) {
        return {.center = exclusion.position, .rotation = exclusion.rotation, .halfExtents = half};
    }

    const Body3D::Transform carrier = exclusion.body->getTransform();
    return {.center = carrier.position + carrier.rotation.rotate(exclusion.position), .rotation = carrier.rotation * exclusion.rotation, .halfExtents = half};
}

// A box of a body moves with the body and never keeps the water from that body itself.
bool ForceField3D::isExcluded(const Body3D& body, math::Vec3 center) const {
    for (const Exclusion& exclusion : options.exclusions) {
        if (exclusion.body && (!exclusion.body->isValid() || *exclusion.body == body)) {
            continue;
        }

        if (placeExclusion(exclusion).contains(center)) {
            return true;
        }
    }

    return false;
}

// An exclusion that the field took with a live body and whose body was destroyed since.
bool ForceField3D::isGone(const Exclusion& exclusion) const {
    return exclusion.body && !exclusion.body->isValid() && std::ranges::any_of(options.exclusions, [&exclusion](const Exclusion& held) { return held.body == exclusion.body; });
}

void ForceField3D::readExclusionBoxes(std::vector<math::Obb3D>& boxes) const {
    boxes.clear();
    for (const Exclusion& exclusion : options.exclusions) {
        if (!exclusion.body || exclusion.body->isValid()) {
            boxes.push_back(placeExclusion(exclusion));
        }
    }
}

// The surface at the center and at the four ends of the footprint of the body along the axes of the box gives the plane through the mean height, tilted by the slope from end to end, and the mean velocity of the water there.
ForceField3D::Surface ForceField3D::getSurfaceUnder(const Body3D& body, math::Vec3 center) const {
    const math::Box3D bounds = body.getBounds();
    const math::Vec3 half = (bounds.max - bounds.min) * 0.5F;
    const math::Vec3 up = options.rotation.rotate({0.0F, 1.0F, 0.0F});
    const math::Vec3 across = options.rotation.rotate({1.0F, 0.0F, 0.0F});
    const math::Vec3 deep = options.rotation.rotate({0.0F, 0.0F, 1.0F});
    const float reachAcross = std::abs(across.x) * half.x + std::abs(across.y) * half.y + std::abs(across.z) * half.z;
    const float reachDeep = std::abs(deep.x) * half.x + std::abs(deep.y) * half.y + std::abs(deep.z) * half.z;

    const Surface middle = getSurface(center);
    const Surface ahead = getSurface(center + across * reachAcross);
    const Surface behind = getSurface(center - across * reachAcross);
    const Surface right = getSurface(center + deep * reachDeep);
    const Surface left = getSurface(center - deep * reachDeep);
    const float heightAhead = math::Vec3::dot(ahead.point, up);
    const float heightBehind = math::Vec3::dot(behind.point, up);
    const float heightRight = math::Vec3::dot(right.point, up);
    const float heightLeft = math::Vec3::dot(left.point, up);
    const float level = (math::Vec3::dot(middle.point, up) + heightAhead + heightBehind + heightRight + heightLeft) / 5.0F;
    const float slopeAcross = reachAcross > 0.0F ? (heightAhead - heightBehind) / (2.0F * reachAcross) : 0.0F;
    const float slopeDeep = reachDeep > 0.0F ? (heightRight - heightLeft) / (2.0F * reachDeep) : 0.0F;

    const math::Vec3 normal = (up - across * slopeAcross - deep * slopeDeep).getNormalized();
    const math::Vec3 point = center + up * (level - math::Vec3::dot(center, up));
    const math::Vec3 velocity = (middle.velocity + ahead.velocity + behind.velocity + right.velocity + left.velocity) / 5.0F;
    return {.point = point, .normal = normal, .velocity = velocity};
}

void ForceField3D::setOptions(const Options& value) {
    Options changed = value;
    std::erase_if(changed.exclusions, [this](const Exclusion& exclusion) { return isGone(exclusion); });
    check(changed);
    wake();
    options = std::move(changed);
    options.rotation = options.rotation.getNormalized();
    shared.reset();
    wake();
}

math::Box3D ForceField3D::getBounds() const {
    if (options.radius > 0.0F) {
        const math::Vec3 reach{options.radius, options.radius, options.radius};
        return {options.position - reach, options.position + reach};
    }

    const math::Vec3 half = options.size * 0.5F + math::Vec3{0.0F, options.waves.getMaxHeight(), 0.0F};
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
    const bool across = std::abs(local.x) <= half.x && std::abs(local.z) <= half.z && local.y >= -half.y;
    if (options.kind != Kind::Buoyancy) {
        return across && local.y <= half.y;
    }

    return across && local.y <= half.y + options.waves.sample({local.x, local.z}, time).height;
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

math::Vec3 ForceField3D::getPush(const Body3D& body, math::Vec3 center) const {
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

void ForceField3D::actOn(Body3D& body, float deltaSeconds) {
    if (options.kind == Kind::Buoyancy) {
        const math::Vec3 center = body.getWorldCenter();
        if (isExcluded(body, center)) {
            return;
        }

        const Surface surface = getSurfaceUnder(body, center);
        const float volume = body.getShape()->getVolume();
        const float bodyDensity = volume > 0.0F ? body.getMass() / volume : 0.0F;
        const float buoyancy = bodyDensity > 0.0F ? options.density / bodyDensity : 0.0F;
        const Body3D::Water water{.surface = surface.point, .normal = surface.normal, .buoyancy = buoyancy, .linearDrag = options.linearDrag, .angularDrag = options.angularDrag, .flow = surface.velocity};
        bodyCount += body.applyBuoyancy(water, deltaSeconds, {.wake = false}) ? 1U : 0U;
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
        body.applyForce(force, std::nullopt, {.wake = false});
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
    for (Body3D& body : nearby) {
        if (body.getType() != Body3D::Type::Dynamic || !body.isAwake()) {
            continue;
        }

        if (options.kind == Kind::Buoyancy || contains(body.getWorldCenter())) {
            actOn(body, deltaSeconds);
        }
    }

    if (options.kind == Kind::Wind) {
        blow(deltaSeconds);
    }

    time += static_cast<double>(deltaSeconds);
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
    for (Body3D& body : nearby) {
        if (body.getType() == Body3D::Type::Dynamic) {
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

// The area and the exclusions without a body lie in the world, so they move with its origin.
void ForceField3D::shift(math::Vec3 offset) {
    shared.reset();
    for (Exclusion& exclusion : options.exclusions) {
        if (!exclusion.body) {
            exclusion.position -= offset;
        }
    }

    options.position -= offset;
}

const std::shared_ptr<const ForceField3D::Shared>& ForceField3D::share() const {
    if (shared == nullptr) {
        shared = std::make_shared<const Shared>(Shared{.options = options, .hash = computeHash(options)});
    }

    return shared;
}

std::uint64_t ForceField3D::computeHash(const Options& value) {
    core::Fnv1a<std::uint64_t> hash;
    hash.mix(static_cast<std::uint64_t>(value.kind));
    hash.mix(static_cast<std::uint64_t>(value.falloff));
    hash.mix(value.mask);
    hash.mix((value.acceleration ? 1U : 0U) | (value.replaceGravity ? 2U : 0U) | (value.enabled ? 4U : 0U));
    physics::StateBytes::mix(hash, {value.position.x, value.position.y, value.position.z, value.rotation.x, value.rotation.y, value.rotation.z, value.rotation.w});
    physics::StateBytes::mix(hash, {value.radius, value.size.x, value.size.y, value.size.z, value.strength, value.direction.x, value.direction.y, value.direction.z, value.minDistance});
    physics::StateBytes::mix(hash, {value.linearDrag, value.angularDrag, value.airDrag, value.density, value.flow.x, value.flow.y, value.flow.z});

    const std::span<const math::GerstnerWaves3D::Wave> waves = value.waves.getWaves();
    hash.mix(static_cast<std::uint64_t>(waves.size()));
    for (const math::GerstnerWaves3D::Wave& wave : waves) {
        physics::StateBytes::mix(hash, {wave.direction.x, wave.direction.y, wave.wavelength, wave.amplitude, wave.steepness, wave.phase});
    }

    hash.mix(static_cast<std::uint64_t>(value.flowMap.size()));
    hash.mix(static_cast<std::uint64_t>(value.flowMapColumns));
    for (const math::Vec2 flow : value.flowMap) {
        physics::StateBytes::mix(hash, {flow.x, flow.y});
    }

    hash.mix(static_cast<std::uint64_t>(value.exclusions.size()));
    for (const auto& [body, position, rotation, size] : value.exclusions) {
        hash.mix(body ? body->getId() : 0);
        physics::StateBytes::mix(hash, {position.x, position.y, position.z, rotation.x, rotation.y, rotation.z, rotation.w, size.x, size.y, size.z});
    }

    return hash.getValue();
}

void ForceField3D::saveState(WorldState3D::Writer& state) const {
    state.share(share());
    state.write(time);
    state.write(static_cast<std::uint64_t>(bodyCount));
}

// The exclusions of a state of another world name the bodies of that world, which hold the same ids here.
bool ForceField3D::restoreState(WorldState3D::Reader& state) {
    std::shared_ptr<const Shared> saved;
    std::uint64_t bodies = 0;
    if (!state.take(saved) || !state.read(time) || !state.read(bodies)) {
        return false;
    }

    bodyCount = static_cast<std::size_t>(bodies);
    if (saved == shared) {
        return true;
    }

    options = saved->options;
    shared = std::move(saved);
    for (Exclusion& exclusion : options.exclusions) {
        if (exclusion.body && exclusion.body->getWorldKey() != world.getKey()) {
            exclusion.body = Body3D(&world, world.getKey(), exclusion.body->getId());
            shared.reset();
        }
    }

    return true;
}

void ForceField3D::hashLayout(core::Fnv1a<std::uint64_t>& hash) const {
    hash.mix(kStateKind);
}

void ForceField3D::hashState(core::Fnv1a<std::uint64_t>& hash) const {
    hash.mix(share()->hash);
    hash.mix(std::bit_cast<std::uint64_t>(time));
    hash.mix(static_cast<std::uint64_t>(bodyCount));
}

} // namespace haylen::physics3d
