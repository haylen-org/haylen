#include "haylen/2d/physics/ForceField2D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "2d/physics/ValueValidator2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/physics/StateBytes.hpp"

namespace haylen::physics2d {

ForceField2D::ForceField2D(PhysicsWorld2D& owner, const Options& settings) : world(owner), options(settings), area(outlineArea(settings)) {
    check(options, area);
    world.requireCapability(world.getCapabilities().shapeParts, Simulation2DClient::kWithoutShapeParts);
    hook = world.addStepHook(PhysicsWorld2D::StepPhase::Before, [this](float deltaSeconds) { update(deltaSeconds); });
    world.addHelper(*this);
    wake();
}

ForceField2D::~ForceField2D() {
    remove();
}

// The bodies that sleep in the field rest on what it does to them, such as a crate that floats in water, so they wake and fall once it goes.
void ForceField2D::remove() {
    if (destroyed) {
        return;
    }

    if (!world.isDestroyed()) {
        wake();
    }

    world.removeHelper(*this);
    destroyed = true;
    hook.disconnect();
    bodyCount = 0;
}

std::vector<math::Vec2> ForceField2D::outlineArea(const Options& value) {
    if (value.radius > 0.0F) {
        return {};
    }

    if (value.size.x <= 0.0F || value.size.y <= 0.0F) {
        return value.points;
    }

    const math::Vec2 half = value.size * 0.5F;
    return {{-half.x, -half.y}, {half.x, -half.y}, {half.x, half.y}, {-half.x, half.y}};
}

void ForceField2D::setOptions(const Options& value) {
    Options changed = value;
    dropGone(changed.exclusions);
    std::vector<math::Vec2> outlined = outlineArea(changed);
    check(changed, outlined);
    wake();
    options = std::move(changed);
    area = std::move(outlined);
    wake();
}

void ForceField2D::check(const Options& value, const std::vector<math::Vec2>& outlined) const {
    ValueValidator2D::checkFinite({value.radius, value.strength, value.density, value.linearDrag, value.angularDrag, value.airDrag, value.lift, value.minDistance}, kFiniteMessage);
    for (const math::Vec2 vector : {value.position, value.direction, value.flow}) {
        ValueValidator2D::checkFinite(vector, kFiniteMessage);
    }

    for (const math::Vec2 point : outlined) {
        ValueValidator2D::checkFinite(point, kFiniteMessage);
    }

    const bool shaped = value.radius > 0.0F || outlined.size() >= 3;
    const bool convex = value.kind != Kind::Buoyancy || (value.radius <= 0.0F && math::Geometry2D::isConvex(outlined));
    const bool drags = value.linearDrag >= 0.0F && value.angularDrag >= 0.0F && value.airDrag >= 0.0F && value.density >= 0.0F && value.minDistance >= 0.0F;
    if (!shaped || !convex || !drags || value.direction.isZero() || (value.falloff == Falloff::InverseSquare && value.minDistance <= 0.0F)) {
        throw std::invalid_argument("A force field needs a circle, a rectangle or a polygon of at least three points, convex for buoyancy, a direction that is not zero, drags, a density and a minimum distance of zero or more, and a minimum distance for an inverse square falloff.");
    }

    checkExclusions(value.exclusions);
}

void ForceField2D::checkExclusions(const std::vector<Exclusion>& exclusions) const {
    for (const Exclusion& exclusion : exclusions) {
        ValueValidator2D::checkFinite(exclusion.position, kFiniteMessage);
        ValueValidator2D::checkFinite(exclusion.size, kFiniteMessage);
        ValueValidator2D::checkFinite(exclusion.rotation, kFiniteMessage);
        if (exclusion.size.x <= 0.0F || exclusion.size.y <= 0.0F) {
            throw std::invalid_argument("An exclusion of a force field needs a size above zero on both axes.");
        }

        if (exclusion.body && (exclusion.body->getWorld() != &world || !exclusion.body->isValid())) {
            throw std::invalid_argument("An exclusion of a force field moves with a live body of its own world.");
        }
    }
}

// A value that the field has already changes nothing, so a field that the app sets again in every frame lets its bodies sleep.
template <typename Value> void ForceField2D::change(Value& setting, const Value& value) {
    if (setting == value) {
        return;
    }

    setting = value;
    wake();
}

void ForceField2D::setEnabled(bool value) {
    change(options.enabled, value);
}

void ForceField2D::setStrength(float value) {
    change(options.strength, ValueValidator2D::checkFinite(value, kFiniteMessage));
}

// The bodies that the field leaves behind rest on what it did to them, so they wake with those it reaches.
void ForceField2D::setPosition(math::Vec2 value) {
    ValueValidator2D::checkFinite(value, kFiniteMessage);
    if (options.position != value) {
        wake();
    }

    change(options.position, value);
}

void ForceField2D::setDirection(math::Vec2 value) {
    if (value.isZero()) {
        throw std::invalid_argument("A force field needs a direction that is not zero.");
    }

    change(options.direction, ValueValidator2D::checkFinite(value, kFiniteMessage));
}

void ForceField2D::setFlow(math::Vec2 value) {
    change(options.flow, ValueValidator2D::checkFinite(value, kFiniteMessage));
}

void ForceField2D::setDensity(float value) {
    change(options.density, ValueValidator2D::checkNotNegative(ValueValidator2D::checkFinite(value, kFiniteMessage), "A force field needs a density of zero or more."));
}

void ForceField2D::setLinearDrag(float value) {
    change(options.linearDrag, ValueValidator2D::checkNotNegative(ValueValidator2D::checkFinite(value, kFiniteMessage), kDragMessage));
}

void ForceField2D::setAngularDrag(float value) {
    change(options.angularDrag, ValueValidator2D::checkNotNegative(ValueValidator2D::checkFinite(value, kFiniteMessage), kDragMessage));
}

void ForceField2D::setAirDrag(float value) {
    change(options.airDrag, ValueValidator2D::checkNotNegative(ValueValidator2D::checkFinite(value, kFiniteMessage), kDragMessage));
}

void ForceField2D::setLift(float value) {
    change(options.lift, ValueValidator2D::checkFinite(value, kFiniteMessage));
}

void ForceField2D::dropGone(std::vector<Exclusion>& exclusions) const {
    // clang-format off
    std::erase_if(exclusions, [this](const Exclusion& exclusion) {
        return exclusion.body && !exclusion.body->isValid() && std::ranges::any_of(options.exclusions, [&exclusion](const Exclusion& held) { return held.body == exclusion.body; });
    });
    // clang-format on
}

void ForceField2D::setExclusions(std::vector<Exclusion> value) {
    dropGone(value);
    checkExclusions(value);
    options.exclusions = std::move(value);
    wake();
}

math::Rect2D ForceField2D::getBounds() const {
    if (options.radius > 0.0F) {
        return {options.position.x - options.radius, options.position.y - options.radius, options.radius * 2.0F, options.radius * 2.0F};
    }

    math::Rect2D bounds = math::Geometry2D::bounds(area);
    bounds.x += options.position.x;
    bounds.y += options.position.y;
    return bounds;
}

bool ForceField2D::contains(math::Vec2 point) const {
    const math::Vec2 local = point - options.position;
    if (options.radius > 0.0F) {
        return local.getLengthSquared() <= options.radius * options.radius;
    }

    return math::Geometry2D::contains(area, local);
}

bool ForceField2D::isExcluded(const Body2D& body) const {
    if (options.exclusions.empty()) {
        return false;
    }

    const math::Vec2 center = body.getWorldCenter();
    for (const Exclusion& exclusion : options.exclusions) {
        if (exclusion.body && (!exclusion.body->isValid() || *exclusion.body == body)) {
            continue;
        }

        const math::Vec2 placed = exclusion.body ? world.getSimulation().toLocalPoint(exclusion.body->getId(), center) : center;
        const math::Vec2 local = (placed - exclusion.position).rotated(-exclusion.rotation);
        if (std::abs(local.x) <= exclusion.size.x * 0.5F && std::abs(local.y) <= exclusion.size.y * 0.5F) {
            return true;
        }
    }

    return false;
}

float ForceField2D::fade(float distance) const noexcept {
    switch (options.falloff) {
    case Falloff::None:
        return 1.0F;
    case Falloff::Linear: {
        const math::Rect2D bounds = getBounds();
        const float reach = options.radius > 0.0F ? options.radius : std::max(bounds.width, bounds.height) * 0.5F;
        return std::max(0.0F, 1.0F - distance / reach);
    }
    case Falloff::InverseSquare:
        break;
    }

    const float ratio = options.minDistance / std::max(distance, options.minDistance);
    return ratio * ratio;
}

void ForceField2D::gather() {
    const Simulation2D& simulation = world.getSimulation();
    simulation.overlapParts(getBounds(), Simulation2D::Space::World, targets);
    // clang-format off
    std::erase_if(targets, [&](const Simulation2D::Part& part) {
        return part.sensor || simulation.getBodyType(part.body) != Body2D::Type::Dynamic || !options.filter.canCollide(part.filter);
    });
    // clang-format on
    std::ranges::sort(targets, [](const Simulation2D::Part& lhs, const Simulation2D::Part& rhs) { return lhs.body < rhs.body || (lhs.body == rhs.body && lhs.id < rhs.id); });
}

void ForceField2D::wake() {
    gather();

    for (const Simulation2D::Part& target : targets) {
        Body2D(&world, target.body).setAwake(true);
    }
}

void ForceField2D::update(float deltaSeconds) {
    bodyCount = 0;

    if (!options.enabled) {
        return;
    }

    gather();

    bool excluded = false;
    for (std::size_t index = 0; index < targets.size(); ++index) {
        const Body2D body(&world, targets[index].body);
        const bool firstPart = index == 0 || targets[index - 1].body != targets[index].body;
        if (firstPart) {
            excluded = isExcluded(body);
            bodyCount += excluded ? 0 : 1;
            dragShare = options.kind == Kind::Buoyancy && !excluded ? limitDrag(body, index, deltaSeconds) : 1.0F;
        }

        if (excluded) {
            continue;
        }

        if (options.kind == Kind::Buoyancy) {
            floatShape(body, targets[index], deltaSeconds);
        } else if (options.kind == Kind::Wind) {
            blowShape(targets[index]);
        } else if (firstPart) {
            push(body);
        }
    }
}

// Pushes a body whose center of mass lies in the area.
void ForceField2D::push(Body2D body) {
    const math::Vec2 center = body.getWorldCenter();
    if (!contains(center)) {
        return;
    }

    const math::Vec2 offset = center - options.position;
    const float distance = offset.getLength();
    math::Vec2 pull{};
    switch (options.kind) {
    case Kind::Radial:
        pull = distance > 0.0F ? offset * (-options.strength * fade(distance) / distance) : math::Vec2{};
        break;
    case Kind::Directional:
        pull = options.direction.getNormalized() * (options.strength * fade(distance));
        break;
    case Kind::Vortex:
        pull = distance > 0.0F ? math::Vec2{-offset.y, offset.x} * (options.strength * fade(distance) / distance) : math::Vec2{};
        break;
    case Kind::Buoyancy:
    case Kind::Wind:
        break;
    }

    const float mass = body.getMass();
    math::Vec2 force = options.acceleration ? pull * mass : pull;
    force -= (body.getLinearVelocity() - options.flow) * (options.linearDrag * mass);
    body.applyForce(force, std::nullopt, {.wake = false});

    if (options.angularDrag > 0.0F) {
        body.applyTorque(-options.angularDrag * body.getInertia() * body.getAngularVelocity(), {.wake = false});
    }
}

// Lifts a shape by the weight of the water it displaces, at the centroid of its part under the surface, and drags that part toward the flow.
void ForceField2D::floatShape(Body2D body, const Simulation2D::Part& part, float deltaSeconds) {
    readOutline(part);
    if (outline.size() < 3) {
        return;
    }

    clipOutline();
    const float wet = submerged.size() < 3 ? 0.0F : std::abs(math::Geometry2D::signedArea(submerged));
    if (wet <= 0.0F) {
        return;
    }

    const float scale = world.getPixelsPerMeter();
    const float displaced = options.density * wet / (scale * scale);
    const math::Vec2 centroid = math::Geometry2D::centroid(submerged);
    math::Vec2 force = world.getGravity() * -displaced;
    force -= (body.getVelocityAt(centroid) - options.flow) * (options.linearDrag * displaced * dragShare);
    body.applyForce(force, centroid, {.wake = false});

    if (options.angularDrag > 0.0F) {
        const float share = wet / std::abs(math::Geometry2D::signedArea(outline));
        const float slowing = std::min(options.angularDrag, 1.0F / deltaSeconds) * share;
        body.applyTorque(-slowing * body.getInertia() * body.getAngularVelocity(), {.wake = false});
    }
}

// The drag of a step takes at most the whole speed of the body through the water, which the water around a body far lighter than it would take many times over.
float ForceField2D::limitDrag(const Body2D& body, std::size_t first, float deltaSeconds) {
    if (options.linearDrag <= 0.0F) {
        return 1.0F;
    }

    float size = 0.0F;
    for (std::size_t index = first; index < targets.size() && targets[index].body == targets[first].body; ++index) {
        readOutline(targets[index]);
        size += outline.size() < 3 ? 0.0F : std::abs(math::Geometry2D::signedArea(outline));
    }

    const float scale = world.getPixelsPerMeter();
    const float pull = options.linearDrag * options.density * size / (scale * scale) * deltaSeconds;
    return pull > body.getMass() ? body.getMass() / pull : 1.0F;
}

// Blows on a part whose middle lies in the area. The simulation pushes it with the air that passes it, by the size it shows that air, and turns the lift of the push across the wind.
void ForceField2D::blowShape(const Simulation2D::Part& part) {
    const math::Vec2 middle = part.bounds.getCenter();
    if (!contains(middle)) {
        return;
    }

    const math::Vec2 wind = options.direction.getNormalized() * (options.strength * fade((middle - options.position).getLength()));
    world.changeSimulation().applyWind(part.id, wind, options.airDrag, options.lift, false);
}

// The part lies in the world, so a round part takes the points of its arcs around its centers there.
void ForceField2D::readOutline(const Simulation2D::Part& part) {
    outline.clear();
    // clang-format off
    const auto addArc = [&](math::Vec2 center, float start) {
        for (int step = 0; step <= kRoundSteps; ++step) {
            const float angle = start + math::Math::kPi * static_cast<float>(step) / static_cast<float>(kRoundSteps);
            outline.push_back(center + math::Vec2{math::Math::cos(angle), math::Math::sin(angle)} * part.radius);
        }
    };
    // clang-format on
    switch (part.kind) {
    case Simulation2D::Part::Kind::Circle:
        addArc(part.points[0], 0.0F);
        outline.pop_back();
        addArc(part.points[0], math::Math::kPi);
        outline.pop_back();
        break;
    case Simulation2D::Part::Kind::Capsule: {
        const float axis = (part.points[1] - part.points[0]).getAngle();
        addArc(part.points[1], axis - math::Math::kHalfPi);
        addArc(part.points[0], axis + math::Math::kHalfPi);
        break;
    }
    case Simulation2D::Part::Kind::Polygon:
        outline.assign(part.points.begin(), part.points.begin() + static_cast<std::ptrdiff_t>(part.pointCount));
        break;
    case Simulation2D::Part::Kind::Segment:
    case Simulation2D::Part::Kind::ChainSegment:
        break;
    }
}

// Sutherland and Hodgman clipping keeps the part of the polygon on the inner side of every edge of the convex area.
void ForceField2D::clipOutline() {
    const float winding = math::Geometry2D::signedArea(area) >= 0.0F ? 1.0F : -1.0F;
    submerged.assign(outline.begin(), outline.end());
    for (std::size_t edge = 0; edge < area.size() && !submerged.empty(); ++edge) {
        const math::Vec2 from = area[edge] + options.position;
        const math::Vec2 to = area[(edge + 1) % area.size()] + options.position;
        const auto side = [&](math::Vec2 point) { return math::Vec2::cross(to - from, point - from) * winding; };
        clipped.clear();
        for (std::size_t index = 0; index < submerged.size(); ++index) {
            const math::Vec2 current = submerged[index];
            const math::Vec2 next = submerged[(index + 1) % submerged.size()];
            const float currentSide = side(current);
            const float nextSide = side(next);

            if (currentSide >= 0.0F) {
                clipped.push_back(current);
            }

            if ((currentSide >= 0.0F) != (nextSide >= 0.0F)) {
                clipped.push_back(math::Vec2::lerp(current, next, currentSide / (currentSide - nextSide)));
            }
        }

        submerged.swap(clipped);
    }
}

// The area, the kind, the filter and the bodies of the exclusions belong to the layout, so the state holds what the setters change besides them and the count of the last step.
void ForceField2D::saveState(std::vector<std::byte>& bytes) const {
    physics::StateBytes::write(bytes, options.enabled);
    physics::StateBytes::write(bytes, options.position);
    physics::StateBytes::write(bytes, options.direction);
    physics::StateBytes::write(bytes, options.flow);
    for (const float value : {options.strength, options.density, options.linearDrag, options.angularDrag, options.airDrag, options.lift}) {
        physics::StateBytes::write(bytes, value);
    }

    for (const Exclusion& exclusion : options.exclusions) {
        physics::StateBytes::write(bytes, exclusion.position);
        physics::StateBytes::write(bytes, exclusion.rotation);
        physics::StateBytes::write(bytes, exclusion.size);
    }

    physics::StateBytes::write(bytes, static_cast<std::uint64_t>(bodyCount));
}

bool ForceField2D::restoreState(std::span<const std::byte>& bytes) {
    const bool placed = physics::StateBytes::read(bytes, options.enabled) && physics::StateBytes::read(bytes, options.position) && physics::StateBytes::read(bytes, options.direction) && physics::StateBytes::read(bytes, options.flow);
    const bool strengths = placed && physics::StateBytes::read(bytes, options.strength) && physics::StateBytes::read(bytes, options.density) && physics::StateBytes::read(bytes, options.linearDrag);
    const bool drags = strengths && physics::StateBytes::read(bytes, options.angularDrag) && physics::StateBytes::read(bytes, options.airDrag) && physics::StateBytes::read(bytes, options.lift);
    if (!drags) {
        return false;
    }

    for (Exclusion& exclusion : options.exclusions) {
        if (!physics::StateBytes::read(bytes, exclusion.position) || !physics::StateBytes::read(bytes, exclusion.rotation) || !physics::StateBytes::read(bytes, exclusion.size)) {
            return false;
        }
    }

    std::uint64_t count = 0;
    if (!physics::StateBytes::read(bytes, count)) {
        return false;
    }

    bodyCount = static_cast<std::size_t>(count);
    return true;
}

void ForceField2D::hashLayout(core::Fnv1a<std::uint64_t>& hash) const {
    hash.mix(kStateKind);
    hash.mix(static_cast<std::uint64_t>(options.exclusions.size()));
    for (const Exclusion& exclusion : options.exclusions) {
        hash.mix(static_cast<std::uint64_t>(exclusion.body && exclusion.body->isValid() ? world.getSimulation().getBodySlot(exclusion.body->getId()) : 0));
    }
}

void ForceField2D::hashState(core::Fnv1a<std::uint64_t>& hash) const {
    physics::StateBytes::mix(hash, {options.position.x, options.position.y, options.direction.x, options.direction.y, options.flow.x, options.flow.y});
    physics::StateBytes::mix(hash, {options.strength, options.density, options.linearDrag, options.angularDrag, options.airDrag, options.lift});
    for (const Exclusion& exclusion : options.exclusions) {
        physics::StateBytes::mix(hash, {exclusion.position.x, exclusion.position.y, exclusion.rotation, exclusion.size.x, exclusion.size.y});
    }

    hash.mix(options.enabled ? 1U : 0U);
    hash.mix(static_cast<std::uint64_t>(bodyCount));
}

} // namespace haylen::physics2d
