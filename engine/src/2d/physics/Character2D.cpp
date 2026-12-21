#include "haylen/2d/physics/Character2D.hpp"

#include <box2d/box2d.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <optional>
#include <span>
#include <stdexcept>

#include "2d/physics/Box2DConverter.hpp"
#include "haylen/2d/physics/World2D.hpp"
#include "haylen/math/Math.hpp"
#include "platform/BoundaryGuard.hpp"

namespace haylen::physics2d {

// The Box2D side of the character: its capsule, the shapes it ignores and the callbacks of its queries.
class Character2D::Query final {
  public:
    // The capsule that collides runs from the top of the character down to the step height above its feet.
    [[nodiscard]] static b2Capsule capsule(const Character2D& character, math::Vec2 center) noexcept {
        const auto& options = character.options;
        const b2Vec2 top = Box2DConverter::toMeters(center + math::Vec2{0.0F, -options.height * 0.5F + options.radius}, character.scale);
        const b2Vec2 bottom = Box2DConverter::toMeters(center + math::Vec2{0.0F, options.height * 0.5F - options.stepHeight - options.radius}, character.scale);
        return {.center1 = top, .center2 = bottom, .radius = options.radius / character.scale};
    }

    // The character passes through sensors and its own body.
    [[nodiscard]] static bool ignores(const Character2D& character, b2ShapeId shape) noexcept {
        return b2Shape_IsSensor(shape) || B2_ID_EQUALS(b2Shape_GetBody(shape), b2LoadBodyId(character.body.getId()));
    }

    // A one-way platform holds the character only on its open side: a surface whose normal leans toward that side, which the character moves into or touches without being inside the platform. A character that drops through platforms passes them all.
    [[nodiscard]] static bool passesOneWay(const Character2D& character, b2ShapeId shape, math::Vec2 normal, bool holding) {
        const auto platform = character.world.oneWayShapes.find(b2StoreShapeId(shape));
        if (platform == character.world.oneWayShapes.end()) {
            return false;
        }

        const math::Vec2 local = platform->second.direction;
        const b2Vec2 side = b2RotateVector(b2Body_GetRotation(b2Shape_GetBody(shape)), {local.x, local.y});
        return !holding || character.world.isDroppingThrough(character.body) || math::Vec2::dot(normal, {side.x, side.y}) < World2D::kOneWayThreshold;
    }

    [[nodiscard]] static bool movesInto(math::Vec2 motion, math::Vec2 normal) noexcept {
        return math::Vec2::dot(motion, normal) < 0.0F;
    }

    static bool addPlane(b2ShapeId shape, const b2PlaneResult* result, void* context) {
        // clang-format off
        return platform::BoundaryGuard::run(__func__, false, [&]() -> bool {
            auto& character = *static_cast<Character2D*>(context);
            const math::Vec2 normal{result->plane.normal.x, result->plane.normal.y};
            if (character.planeCount < kPlaneCapacity && !ignores(character, shape) && !passesOneWay(character, shape, normal, result->plane.offset <= World2D::kOneWayDepth)) {
                character.planes[character.planeCount++] = {.normal = normal, .offset = result->plane.offset, .shape = b2StoreShapeId(shape)};
            }

            return true;
        });
        // clang-format on
    }

    struct Search {
        const Character2D* character = nullptr;
        math::Vec2 motion{};
        Probe probe{};
    };

    // Shapes the capsule already touches are what the planes handle, so the sweep looks past them.
    static float addHit(b2ShapeId shape, b2Vec2 point, b2Vec2 normal, float fraction, void* context) {
        // clang-format off
        return platform::BoundaryGuard::run(__func__, 0.0F, [&]() -> float {
            auto& search = *static_cast<Search*>(context);
            if (fraction <= 0.0F || ignores(*search.character, shape) || passesOneWay(*search.character, shape, {normal.x, normal.y}, movesInto(search.motion, {normal.x, normal.y}))) {
                return -1.0F;
            }

            search.probe = {.hit = true, .fraction = fraction, .normal = {normal.x, normal.y}, .point = {point.x, point.y}, .shape = b2StoreShapeId(shape)};
            return fraction;
        });
        // clang-format on
    }

    [[nodiscard]] static b2Vec2 meters(math::Vec2 value) noexcept {
        return {value.x, value.y};
    }
};

Character2D::Character2D(World2D& owner, const Options& settings) : world(owner), options(settings), position(settings.position), scale(owner.getPixelsPerMeter()) {
    if (!(options.radius / scale > 2.0F * Box2DConverter::kLinearSlop) || !(options.stepHeight >= 0.0F) || !(options.height - options.stepHeight >= options.radius * 2.0F)) {
        throw std::invalid_argument("A character needs a radius of more than 0.01 meters, a step height of zero or more and a height that leaves twice the radius above the step height.");
    }

    if (!(options.strength >= 0.0F)) {
        throw std::invalid_argument("A character needs a strength of zero or more.");
    }

    setMaxSlopeAngle(options.maxSlopeAngle);
    setFloorDistance(options.floorDistance);

    const float top = -options.height * 0.5F + options.radius;
    const float bottom = options.height * 0.5F - options.stepHeight - options.radius;
    const std::shared_ptr<const CollisionShape2D> capsule = CollisionShape2D::make(CollisionShape2D::Capsule{.first = {0.0F, top}, .second = {0.0F, bottom}, .radius = options.radius});
    body = world.addBody({.type = Body2D::Type::Kinematic, .shape = capsule, .filter = options.filter, .events = {.contact = false, .hit = false}, .position = position, .locks = {.rotation = true}});
    stand(false);
}

Character2D::~Character2D() {
    destroy();
}

void Character2D::destroy() {
    body.destroy();
}

void Character2D::setMaxSlopeAngle(float value) {
    if (!(value >= 0.0F && value < math::Math::kHalfPi)) {
        throw std::invalid_argument("A character needs a slope of zero or more and below half pi radians.");
    }

    options.maxSlopeAngle = value;
}

void Character2D::setFloorDistance(float value) {
    if (!std::isfinite(value) || value < 0.0F) {
        throw std::invalid_argument("A character needs a finite floor distance of zero or more.");
    }

    options.floorDistance = value;
}

// Ground faces up, which is negative y on screen, at most the slope limit away from straight up.
bool Character2D::isWalkable(math::Vec2 normal) const noexcept {
    return -normal.y >= std::cos(options.maxSlopeAngle) - 1e-4F;
}

// Gathers the surfaces the capsule touches. On the ground, surfaces too steep to stand on act as walls, so walking never climbs them.
void Character2D::gatherPlanes(bool flattenSteep) {
    planeCount = 0;
    const b2Capsule capsule = Query::capsule(*this, position);
    b2World_CollideMover(b2LoadWorldId(world.getHandle()), b2Pos_zero, &capsule, Box2DConverter::toQueryFilter(options.filter), &Query::addPlane, this);

    if (!flattenSteep) {
        return;
    }

    for (Plane& plane : std::span(planes.data(), planeCount)) {
        if (!isWalkable(plane.normal) && plane.normal.y < 0.0F && plane.normal.x != 0.0F) {
            plane.normal = {std::copysign(1.0F, plane.normal.x), 0.0F};
        }
    }
}

Character2D::Probe Character2D::cast(math::Vec2 from, math::Vec2 translation) const {
    Query::Search search{.character = this, .motion = translation};
    const b2Capsule capsule = Query::capsule(*this, from);
    const b2ShapeProxy proxy = b2MakeProxy(&capsule.center1, 2, capsule.radius);
    b2World_CastShape(b2LoadWorldId(world.getHandle()), b2Pos_zero, &proxy, Box2DConverter::toMeters(translation, scale), Box2DConverter::toQueryFilter(options.filter), &Query::addHit, &search);
    return search.probe;
}

// On a slope the round bottom of the capsule stands farther above the ground under its center, so the ray reaches the steepest walkable ground too.
Character2D::Probe Character2D::castGround(float reach) const {
    Query::Search search{.character = this, .motion = {0.0F, 1.0F}};
    const math::Vec2 origin = position + math::Vec2{0.0F, options.height * 0.5F - options.stepHeight - options.radius};
    const float length = options.stepHeight + options.radius / std::cos(options.maxSlopeAngle) + reach;
    b2World_CastRay(b2LoadWorldId(world.getHandle()), Box2DConverter::toMeters(origin, scale), {0.0F, length / scale}, Box2DConverter::toQueryFilter(options.filter), &Query::addHit, &search);
    return search.probe;
}

// Solves the planes for what is left of the delta and sweeps the capsule as far as it goes, a few times.
math::Vec2 Character2D::slide(math::Vec2 delta, bool flattenSteep) {
    const math::Vec2 start = position;
    const math::Vec2 target = position + delta;
    for (int iteration = 0; iteration < kIterations; ++iteration) {
        gatherPlanes(flattenSteep);
        std::array<b2CollisionPlane, kPlaneCapacity> solverPlanes{};
        for (std::size_t index = 0; index < planeCount; ++index) {
            solverPlanes[index] = {.plane = {Query::meters(planes[index].normal), planes[index].offset}, .pushLimit = FLT_MAX, .push = 0.0F, .clipVelocity = true};
        }

        const b2PlaneSolverResult solved = b2SolvePlanes(Box2DConverter::toMeters(target - position, scale), solverPlanes.data(), static_cast<int>(planeCount));
        const math::Vec2 translation = Box2DConverter::toPixels(solved.delta, scale);
        const math::Vec2 step = translation * cast(position, translation).fraction;
        position += step;

        if (step.getLength() < kTolerance * scale) {
            break;
        }
    }

    return position - start;
}

// The ray finds ground from inside the bottom of the capsule down to the feet, or past them by the snap distance, and the character stands on what it finds, with its round bottom touching a slope and its feet on flat ground, rising onto steps without going through a ceiling.
void Character2D::stand(bool snap) {
    const float reach = (snap ? options.floorDistance : 0.0F) + kSkin * 2.0F * scale;
    const Probe ground = castGround(reach);
    touching = ground.hit;
    grounded = ground.hit && isWalkable(ground.normal);
    groundNormal = ground.hit ? ground.normal : math::Vec2{0.0F, -1.0F};
    groundShape = ground.shape;
    groundPoint = ground.point;
    if (grounded) {
        const float bottom = position.y + options.height * 0.5F - options.stepHeight - options.radius;
        const float clearance = options.stepHeight + options.radius / -ground.normal.y + kSkin * scale;
        float lift = ground.point.y * scale - clearance - bottom;
        if (lift < 0.0F) {
            lift *= cast(position, {0.0F, lift}).fraction;
        }

        position.y += lift;
        const b2Vec2 anchor = b2Body_GetLocalPoint(b2Shape_GetBody(b2LoadShapeId(groundShape)), Query::meters(groundPoint));
        groundAnchor = {anchor.x, anchor.y};
    }

    gatherPlanes(false);
    onWall = false;
    onCeiling = false;
    for (const Plane& plane : std::span(planes.data(), planeCount)) {
        onCeiling = onCeiling || plane.normal.y > 0.5F;
        onWall = onWall || (!isWalkable(plane.normal) && std::abs(plane.normal.x) >= 0.5F);
    }
}

// The point under the feet moves with the ground body, and the character follows it.
math::Vec2 Character2D::followGround() const {
    if (!grounded || !b2Shape_IsValid(b2LoadShapeId(groundShape))) {
        return {};
    }

    const b2Vec2 moved = b2Body_GetWorldPoint(b2Shape_GetBody(b2LoadShapeId(groundShape)), Query::meters(groundAnchor));
    return math::Vec2{moved.x - groundPoint.x, moved.y - groundPoint.y} * scale;
}

// Pushes the dynamic bodies the delta runs into toward the speed the character asks for, with at most the push force.
void Character2D::push(math::Vec2 delta) {
    const float seconds = world.getLastStep();
    if (options.strength <= 0.0F || seconds <= 0.0F) {
        return;
    }

    const b2Vec2 wanted = Box2DConverter::toMeters(delta, scale);
    const b2Vec2 middle = Box2DConverter::toMeters(position, scale);
    for (const Plane& plane : std::span(planes.data(), planeCount)) {
        const b2BodyId pushed = b2Shape_GetBody(b2LoadShapeId(plane.shape));
        const float into = -(wanted.x * plane.normal.x + wanted.y * plane.normal.y);
        if (into <= 0.0F || b2Body_GetType(pushed) != b2_dynamicBody) {
            continue;
        }

        // The character pushes at the height of its middle, so a crate slides instead of tipping over its foot.
        const b2Vec2 direction = Query::meters(-plane.normal);
        const b2Vec2 point = b2Body_GetWorldCenter(pushed);
        const float missing = into / seconds - b2Dot(b2Body_GetLinearVelocity(pushed), direction);
        if (missing > 0.0F) {
            const float impulse = std::min(b2Body_GetMass(pushed) * missing, options.strength / scale * seconds);
            b2Body_ApplyLinearImpulse(pushed, b2MulSV(impulse, direction), {point.x, std::min(point.y, middle.y)}, true);
        }
    }
}

math::Vec2 Character2D::move(math::Vec2 delta) {
    if (!body.isValid()) {
        throw std::logic_error("The character was destroyed.");
    }

    const math::Vec2 start = position;
    const bool wasGrounded = grounded;
    const bool rising = delta.y < 0.0F;

    // On the ground the character walks along it at the full sideways length, and the ground holds what pulls it down.
    math::Vec2 wanted = delta + followGround();
    if (wasGrounded && !rising) {
        wanted = math::Vec2{-groundNormal.y, groundNormal.x} * delta.x + followGround();
    }

    gatherPlanes(wasGrounded);
    push(wanted);
    slide(wanted, wasGrounded);

    if (rising) {
        grounded = false;
        touching = false;
        groundNormal = {0.0F, -1.0F};
        gatherPlanes(false);
        onCeiling = std::ranges::any_of(std::span(planes.data(), planeCount), [](const Plane& plane) { return plane.normal.y > 0.5F; });
    } else {
        stand(wasGrounded);
    }

    moveBody();
    return position - start;
}

math::Vec2 Character2D::clip(math::Vec2 velocity) const {
    for (const Plane& plane : std::span(planes.data(), planeCount)) {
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

void Character2D::dropThrough(float seconds) {
    body.dropThrough(seconds);
    grounded = false;
    touching = false;
}

void Character2D::setPosition(math::Vec2 value) {
    position = value;
    body.setTransform(position, 0.0F);
    stand(false);
}

CharacterGround2D Character2D::getGround() const {
    CharacterGround2D ground;
    if (!touching) {
        return ground;
    }

    ground.state = grounded ? CharacterGround2D::State::OnGround : CharacterGround2D::State::OnSteepGround;
    ground.position = groundPoint * scale;
    ground.normal = groundNormal;
    const b2ShapeId shape = b2LoadShapeId(groundShape);
    if (b2Shape_IsValid(shape)) {
        const b2BodyId standing = b2Shape_GetBody(shape);
        ground.body = Body2D(&world, b2StoreBodyId(standing));
        ground.velocity = Box2DConverter::toPixels(b2Body_GetWorldPointVelocity(standing, Query::meters(groundPoint)), scale);
    }

    return ground;
}

// The body follows by velocity over the next step, so what it touches is pushed instead of shoved apart.
void Character2D::moveBody() {
    if (world.getLastStep() > 0.0F) {
        body.moveTo(position, 0.0F, world.getLastStep());
        return;
    }

    body.setTransform(position, 0.0F);
}

} // namespace haylen::physics2d
