#include "2d/physics/box2d/CharacterMotion2D.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <span>
#include <vector>

#include "2d/physics/box2d/Converter2D.hpp"
#include "2d/physics/box2d/Simulation2D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/physics/StateBytes.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::physics2d::box2d {

CharacterMotion2D::CharacterMotion2D(Simulation2D& owner, std::uint64_t body, const Character2D::Options& settings) : simulation(owner), id(body), options(settings), capsule(Character2D::readCapsule(settings.shape.get())), scale(owner.getScale()), position(settings.position) {}

b2Capsule CharacterMotion2D::makeCapsule(math::Vec2 center) const noexcept {
    const b2Vec2 top = Converter2D::toMeters(center + capsule.first, scale);
    const b2Vec2 bottom = Converter2D::toMeters(center + math::Vec2{0.0F, capsule.second.y - options.stepHeight}, scale);
    return {.center1 = top, .center2 = bottom, .radius = capsule.radius / scale};
}

bool CharacterMotion2D::ignores(b2ShapeId shape) const noexcept {
    const std::uint64_t body = b2StoreBodyId(b2Shape_GetBody(shape));
    return b2Shape_IsSensor(shape) || body == id || body == carrier;
}

bool CharacterMotion2D::passesOneWay(b2ShapeId shape, math::Vec2 normal, bool holding) const {
    const auto platform = simulation.getOneWayShapes().find(b2StoreShapeId(shape));
    if (platform == simulation.getOneWayShapes().end()) {
        return false;
    }

    const math::Vec2 local = platform->second.direction;
    const b2Vec2 side = b2RotateVector(b2Body_GetRotation(b2Shape_GetBody(shape)), {local.x, local.y});
    return !holding || simulation.isDroppingThrough(id) || math::Vec2::dot(normal, {side.x, side.y}) < Simulation2D::kOneWayThreshold;
}

bool CharacterMotion2D::addPlane(b2ShapeId shape, const b2PlaneResult* result, void* context) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, false, [&]() -> bool {
        auto& gathering = *static_cast<Gathering*>(context);
        const CharacterMotion2D& motion = *gathering.motion;
        Contacts& found = gathering.contacts;
        const math::Vec2 normal{result->plane.normal.x, result->plane.normal.y};
        if (found.count < kPlaneCapacity && !motion.ignores(shape) && !motion.passesOneWay(shape, normal, result->plane.offset <= Simulation2D::kOneWayDepth)) {
            found.planes[found.count++] = {.normal = normal, .offset = result->plane.offset, .shape = b2StoreShapeId(shape)};
        }

        return true;
    });
    // clang-format on
}

// Shapes the capsule already touches are what the planes handle, so the sweep looks past them.
float CharacterMotion2D::addHit(b2ShapeId shape, b2Pos point, b2Vec2 normal, float fraction, void* context) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, 0.0F, [&]() -> float {
        auto& search = *static_cast<Search*>(context);
        const math::Vec2 facing{normal.x, normal.y};
        const bool movesInto = math::Vec2::dot(search.direction, facing) < 0.0F;
        if (fraction <= 0.0F || search.motion->ignores(shape) || search.motion->passesOneWay(shape, facing, movesInto)) {
            return -1.0F;
        }

        search.probe = {.hit = true, .fraction = fraction, .normal = facing, .point = {point.x, point.y}, .shape = b2StoreShapeId(shape)};
        return fraction;
    });
    // clang-format on
}

b2Vec2 CharacterMotion2D::toVector(math::Vec2 value) noexcept {
    return {value.x, value.y};
}

// Ground faces up, which is negative y on screen, at most the slope limit away from straight up.
bool CharacterMotion2D::isWalkable(math::Vec2 normal) const noexcept {
    return -normal.y >= math::Math::cos(options.maxSlopeAngle) - 1e-4F;
}

CharacterMotion2D::Contacts CharacterMotion2D::gatherContacts(bool flattenSteep) const {
    Gathering gathering{.motion = this};
    const b2Capsule mover = makeCapsule(position);
    b2World_CollideMover(simulation.getWorld(), b2Pos_zero, &mover, Converter2D::toQueryFilter(options.filter), &addPlane, &gathering);

    if (flattenSteep) {
        for (Plane& plane : gathering.contacts.view()) {
            if (!isWalkable(plane.normal) && plane.normal.y < 0.0F && plane.normal.x != 0.0F) {
                plane.normal = {std::copysign(1.0F, plane.normal.x), 0.0F};
            }
        }
    }

    return gathering.contacts;
}

CharacterMotion2D::Probe CharacterMotion2D::cast(math::Vec2 from, math::Vec2 translation) const {
    Search search{.motion = this, .direction = translation};
    const b2Capsule mover = makeCapsule(from);
    const b2ShapeProxy proxy = b2MakeProxy(&mover.center1, 2, mover.radius);
    b2World_CastShape(simulation.getWorld(), b2Pos_zero, &proxy, Converter2D::toMeters(translation, scale), Converter2D::toQueryFilter(options.filter), &addHit, &search);
    return search.probe;
}

// On a slope the round bottom of the capsule stands farther above the ground under its center, so the ray reaches the steepest walkable ground too.
CharacterMotion2D::Probe CharacterMotion2D::castGround(float reach) const {
    Search search{.motion = this, .direction = {0.0F, 1.0F}};
    const math::Vec2 origin = position + math::Vec2{0.0F, capsule.second.y - options.stepHeight};
    const float length = options.stepHeight + capsule.radius / math::Math::cos(options.maxSlopeAngle) + reach;
    b2World_CastRay(simulation.getWorld(), Converter2D::toMeters(origin, scale), {0.0F, length / scale}, Converter2D::toQueryFilter(options.filter), &addHit, &search);
    return search.probe;
}

// Solves the planes for what is left of the delta and sweeps the capsule as far as it goes, a few times.
math::Vec2 CharacterMotion2D::slide(math::Vec2 delta, bool flattenSteep) {
    const math::Vec2 start = position;
    const math::Vec2 target = position + delta;
    for (int iteration = 0; iteration < kIterations; ++iteration) {
        const Contacts met = gatherContacts(flattenSteep);
        std::array<b2CollisionPlane, kPlaneCapacity> solverPlanes{};
        for (std::size_t index = 0; index < met.count; ++index) {
            solverPlanes[index] = {.plane = {toVector(met.planes[index].normal), met.planes[index].offset}, .pushLimit = FLT_MAX, .push = 0.0F, .clipVelocity = true};
        }

        const b2PlaneSolverResult solved = b2SolvePlanes(Converter2D::toMeters(target - position, scale), solverPlanes.data(), static_cast<int>(met.count));
        const math::Vec2 translation = Converter2D::toPixels(solved.delta, scale);
        const math::Vec2 step = translation * cast(position, translation).fraction;
        position += step;

        if (step.getLength() < kTolerance * scale) {
            break;
        }
    }

    return position - start;
}

// The round bottom of the capsule comes down on what lies beside its center, such as the edge of a platform or both sides of a gap that the ray falls through. The sweep starts one radius higher, so it also finds an edge that the bottom already touches.
CharacterMotion2D::Probe CharacterMotion2D::castEdge(float reach) const {
    return cast(position - math::Vec2{0.0F, capsule.radius}, {0.0F, capsule.radius + options.stepHeight + reach});
}

// The ray finds ground from inside the bottom of the capsule down to the feet, or past them by the snap distance, and the character stands on what it finds, with its round bottom touching a slope and its feet on flat ground, rising onto steps without going through a ceiling. Where the ray finds nothing to stand on, the round bottom of the feet rests on the edge that they reach.
void CharacterMotion2D::stand(bool snap) {
    const float reach = (snap ? options.floorDistance : 0.0F) + kSkin * 2.0F * scale;
    Probe ground = castGround(reach);
    grounded = ground.hit && isWalkable(ground.normal);
    float rise = grounded ? capsule.radius / -ground.normal.y : 0.0F;
    if (!grounded) {
        const Probe edge = castEdge(reach);
        if (edge.hit && isWalkable(edge.normal)) {
            const float aside = edge.point.x * scale - position.x;
            ground = edge;
            grounded = true;
            rise = std::sqrt(std::max(0.0F, capsule.radius * capsule.radius - aside * aside));
        }
    }

    touching = ground.hit;
    groundNormal = ground.hit ? ground.normal : math::Vec2{0.0F, -1.0F};
    groundShape = ground.shape;
    groundPoint = ground.point;
    if (!touching) {
        return;
    }

    const b2Vec2 anchor = b2Body_GetLocalPoint(b2Shape_GetBody(b2LoadShapeId(groundShape)), toVector(groundPoint));
    groundAnchor = {anchor.x, anchor.y};
    if (grounded) {
        const float bottom = position.y + capsule.second.y - options.stepHeight;
        const float clearance = options.stepHeight + rise + kSkin * scale;
        float lift = ground.point.y * scale - clearance - bottom;
        if (lift < 0.0F) {
            lift *= cast(position, {0.0F, lift}).fraction;
        }

        position.y += lift;
    }
}

void CharacterMotion2D::readSides() {
    touched = gatherContacts(false);
    onWall = false;
    onCeiling = false;
    for (const Plane& plane : touched.view()) {
        onCeiling = onCeiling || plane.normal.y > 0.5F;
        onWall = onWall || (!isWalkable(plane.normal) && std::abs(plane.normal.x) >= 0.5F);
    }
}

// The way that the point under the feet went since the last move beyond the way that the character already took with it, such as the one of a ground that a teleport moved or that changed its speed.
math::Vec2 CharacterMotion2D::followGround() const {
    if (!grounded || !b2Shape_IsValid(b2LoadShapeId(groundShape))) {
        return {};
    }

    const b2Vec2 moved = b2Body_GetWorldPoint(b2Shape_GetBody(b2LoadShapeId(groundShape)), toVector(groundAnchor));
    return math::Vec2{moved.x - groundPoint.x, moved.y - groundPoint.y} * scale;
}

// The way that the point under the feet goes in the coming step, which lasts as long as the last one.
math::Vec2 CharacterMotion2D::getGroundWay() const {
    if (!grounded || !b2Shape_IsValid(b2LoadShapeId(groundShape))) {
        return {};
    }

    const b2Vec2 velocity = b2Body_GetLocalPointVelocity(b2Shape_GetBody(b2LoadShapeId(groundShape)), toVector(groundAnchor));
    return Converter2D::toPixels(velocity, scale) * simulation.getLastStep();
}

// The ground moves away under the character in the same step, so only what else stands in the way stops it.
void CharacterMotion2D::ride() {
    const math::Vec2 way = getGroundWay();
    if (way == math::Vec2{}) {
        return;
    }

    carrier = b2StoreBodyId(b2Shape_GetBody(b2LoadShapeId(groundShape)));
    groundPoint += slide(way, true) / scale;
    carrier = 0;
}

// Pushes the dynamic bodies the delta runs into toward the speed the character asks for, with at most the push force.
void CharacterMotion2D::push(const Contacts& met, math::Vec2 delta) {
    const float seconds = simulation.getLastStep();
    if (options.strength <= 0.0F || seconds <= 0.0F) {
        return;
    }

    const b2Vec2 wanted = Converter2D::toMeters(delta, scale);
    const b2Vec2 middle = Converter2D::toMeters(position + (capsule.first + capsule.second) * 0.5F, scale);
    for (const Plane& plane : met.view()) {
        const b2BodyId pushed = b2Shape_GetBody(b2LoadShapeId(plane.shape));
        const float into = -(wanted.x * plane.normal.x + wanted.y * plane.normal.y);
        if (into <= 0.0F || b2Body_GetType(pushed) != b2_dynamicBody) {
            continue;
        }

        // The character pushes at the height of its middle, so a crate slides instead of tipping over its foot.
        const b2Vec2 direction = toVector(-plane.normal);
        const b2Vec2 point = b2Body_GetWorldCenter(pushed);
        const float missing = into / seconds - b2Dot(b2Body_GetLinearVelocity(pushed), direction);
        if (missing > 0.0F) {
            const float impulse = std::min(b2Body_GetMass(pushed) * missing, options.strength / scale * seconds);
            b2Body_ApplyLinearImpulse(pushed, b2MulSV(impulse, direction), {point.x, std::min(point.y, middle.y)}, true);
        }
    }
}

// On the ground the character walks along it at the full sideways length, and the ground holds what pulls it down.
CharacterMotion2D::State CharacterMotion2D::move(math::Vec2 delta) {
    const bool wasGrounded = grounded;
    const bool rising = delta.y < 0.0F;
    const math::Vec2 walked = wasGrounded && !rising ? math::Vec2{-groundNormal.y, groundNormal.x} * delta.x : delta;
    const math::Vec2 wanted = walked + followGround();
    push(gatherContacts(wasGrounded), rising ? wanted : wanted + getGroundWay());
    slide(wanted, wasGrounded);

    if (rising) {
        grounded = false;
        touching = false;
        groundNormal = {0.0F, -1.0F};
    } else {
        stand(wasGrounded);
    }

    readSides();
    ride();

    moveBody();
    return getState();
}

CharacterMotion2D::State CharacterMotion2D::setPosition(math::Vec2 value) {
    position = value;
    simulation.setBodyTransform(id, {.position = position, .rotation = 0.0F});
    stand(false);
    readSides();
    return getState();
}

bool CharacterMotion2D::setShape(const std::shared_ptr<const CollisionShape2D>& shape, Fit fit) {
    const CollisionShape2D::Capsule next = Character2D::readCapsule(shape.get());
    if (fit == Fit::Checked && !fits(next)) {
        return false;
    }

    capsule = next;
    options.shape = shape;
    simulation.setCharacterShape(id, Character2D::makeBodyShape(*shape, options.stepHeight));
    return true;
}

bool CharacterMotion2D::fits(const CollisionShape2D::Capsule& next) const {
    const float radius = next.radius / scale;
    const std::array<b2Vec2, 2> ends{Converter2D::toMeters(position + next.first, scale), Converter2D::toMeters(position + math::Vec2{0.0F, next.second.y - options.stepHeight}, scale)};
    const b2ShapeProxy proxy = b2MakeProxy(ends.data(), static_cast<int>(ends.size()), radius - std::min(kFitMargin, radius * 0.5F));
    Room room{.motion = this};
    b2World_OverlapShape(simulation.getWorld(), b2Pos_zero, &proxy, Converter2D::toQueryFilter(options.filter), &findBlock, &room);
    return !room.blocked;
}

bool CharacterMotion2D::findBlock(b2ShapeId shape, void* context) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, false, [&]() -> bool {
        auto& room = *static_cast<Room*>(context);
        const bool passes = room.motion->ignores(shape) || room.motion->simulation.getOneWayShapes().contains(b2StoreShapeId(shape));
        room.blocked = room.blocked || !passes;
        return !room.blocked;
    });
    // clang-format on
}

math::Vec2 CharacterMotion2D::clip(math::Vec2 velocity) const {
    for (const Plane& plane : touched.view()) {
        // Dynamic bodies give way to the pushes of the character, so the speed toward them stays.
        const b2ShapeId shape = b2LoadShapeId(plane.shape);
        if (b2Shape_IsValid(shape) && b2Body_GetType(b2Shape_GetBody(shape)) == b2_dynamicBody) {
            continue;
        }

        velocity -= plane.normal * std::min(0.0F, math::Vec2::dot(velocity, plane.normal));
    }

    // Ground holds the character straight up, so a landing on a slope stops it instead of turning the fall into a slide.
    if (grounded) {
        velocity.y = std::min(velocity.y, 0.0F);
    }

    return velocity;
}

void CharacterMotion2D::leaveGround() {
    grounded = false;
    touching = false;
}

CharacterMotion2D::Ground CharacterMotion2D::getGround() const {
    Ground ground;
    if (!touching) {
        return ground;
    }

    ground.state = grounded ? CharacterGround2D::State::OnGround : CharacterGround2D::State::OnSteepGround;
    ground.position = groundPoint * scale;
    ground.normal = groundNormal;
    const b2ShapeId shape = b2LoadShapeId(groundShape);
    if (b2Shape_IsValid(shape)) {
        const b2BodyId standing = b2Shape_GetBody(shape);
        ground.body = b2StoreBodyId(standing);
        ground.velocity = Converter2D::toPixels(b2Body_GetLocalPointVelocity(standing, toVector(groundAnchor)), scale);
    }

    return ground;
}

void CharacterMotion2D::configure(float maxSlopeAngle, float floorDistance) {
    options.maxSlopeAngle = maxSlopeAngle;
    options.floorDistance = floorDistance;
}

// The surfaces of the last move stay, since `clip` takes the speed of the character along them until the next move.
void CharacterMotion2D::saveState(std::vector<std::byte>& bytes) const {
    physics::StateBytes::write(bytes, position);
    physics::StateBytes::write(bytes, static_cast<std::uint64_t>(touched.count));
    for (const Plane& plane : touched.view()) {
        physics::StateBytes::write(bytes, plane.normal);
        physics::StateBytes::write(bytes, plane.offset);
        physics::StateBytes::write(bytes, Simulation2D::toLocalId(plane.shape));
    }

    for (const bool value : {grounded, touching, onWall, onCeiling}) {
        physics::StateBytes::write(bytes, value);
    }

    physics::StateBytes::write(bytes, groundNormal);
    physics::StateBytes::write(bytes, Simulation2D::toLocalId(groundShape));
    physics::StateBytes::write(bytes, groundPoint);
    physics::StateBytes::write(bytes, groundAnchor);
}

bool CharacterMotion2D::restoreState(std::span<const std::byte>& bytes) {
    std::uint64_t count = 0;
    if (!physics::StateBytes::read(bytes, position) || !physics::StateBytes::read(bytes, count) || count > touched.planes.size()) {
        return false;
    }

    touched.count = static_cast<std::size_t>(count);
    for (Plane& plane : touched.view()) {
        std::uint64_t shape = 0;
        if (!physics::StateBytes::read(bytes, plane.normal) || !physics::StateBytes::read(bytes, plane.offset) || !physics::StateBytes::read(bytes, shape)) {
            return false;
        }

        plane.shape = simulation.toWorldId(shape);
    }

    std::uint64_t ground = 0;
    const bool touches = physics::StateBytes::read(bytes, grounded) && physics::StateBytes::read(bytes, touching) && physics::StateBytes::read(bytes, onWall) && physics::StateBytes::read(bytes, onCeiling);
    const bool restored = touches && physics::StateBytes::read(bytes, groundNormal) && physics::StateBytes::read(bytes, ground) && physics::StateBytes::read(bytes, groundPoint) && physics::StateBytes::read(bytes, groundAnchor);
    groundShape = simulation.toWorldId(ground);
    return restored;
}

void CharacterMotion2D::hashState(core::Fnv1a<std::uint64_t>& hash) const {
    physics::StateBytes::mix(hash, {position.x, position.y, groundNormal.x, groundNormal.y, groundPoint.x, groundPoint.y, groundAnchor.x, groundAnchor.y});
    hash.mix((grounded ? 1U : 0U) | (touching ? 2U : 0U) | (onWall ? 4U : 0U) | (onCeiling ? 8U : 0U));
    hash.mix(Simulation2D::toLocalId(groundShape));
    hash.mix(static_cast<std::uint64_t>(touched.count));
    for (const Plane& plane : touched.view()) {
        physics::StateBytes::mix(hash, {plane.normal.x, plane.normal.y, plane.offset});
        hash.mix(Simulation2D::toLocalId(plane.shape));
    }
}

// The body follows by velocity over the next step, so what it touches is pushed instead of shoved apart.
void CharacterMotion2D::moveBody() {
    const Body2D::Transform target{.position = position, .rotation = 0.0F};
    if (simulation.getLastStep() > 0.0F) {
        simulation.moveBody(id, target, simulation.getLastStep());
        return;
    }

    simulation.setBodyTransform(id, target);
}

CharacterMotion2D::State CharacterMotion2D::getState() const noexcept {
    return {.position = position, .grounded = grounded, .onWall = onWall, .onCeiling = onCeiling};
}

} // namespace haylen::physics2d::box2d
