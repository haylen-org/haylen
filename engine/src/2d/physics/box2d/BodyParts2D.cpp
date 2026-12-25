#include "2d/physics/box2d/BodyParts2D.hpp"

#include <algorithm>
#include <array>
#include <stdexcept>
#include <variant>

#include "2d/physics/box2d/Converter2D.hpp"
#include "2d/physics/box2d/Simulation2D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::physics2d::box2d {

BodyParts2D::BodyParts2D(Simulation2D& owner, std::uint64_t body) noexcept : simulation(owner), id(body) {}

std::vector<b2ShapeId> BodyParts2D::read(std::uint64_t body) {
    const b2BodyId loaded = b2LoadBodyId(body);
    std::vector<b2ShapeId> parts(static_cast<std::size_t>(b2Body_GetShapeCount(loaded)));
    b2Body_GetShapes(loaded, parts.data(), static_cast<int>(parts.size()));
    return parts;
}

physics2d::Simulation2D::Part BodyParts2D::readPart(b2ShapeId part, physics2d::Simulation2D::Space space, float scale) {
    using Part = physics2d::Simulation2D::Part;
    const b2BodyId body = b2Shape_GetBody(part);
    const b2Transform transform = space == physics2d::Simulation2D::Space::World ? b2Body_GetTransform(body) : b2Transform_identity;
    const auto place = [&transform, scale](b2Vec2 point) { return Converter2D::toPixels(b2TransformPoint(transform, point), scale); };
    Part read{.id = b2StoreShapeId(part), .body = b2StoreBodyId(body), .shape = Converter2D::toChild(part), .filter = Converter2D::toCollisionFilter(b2Shape_GetFilter(part)), .sensor = b2Shape_IsSensor(part), .bounds = Converter2D::toRect(b2Shape_GetBounds(part), scale)};
    switch (b2Shape_GetType(part)) {
    case b2_circleShape: {
        const b2Circle circle = b2Shape_GetCircle(part);
        read.kind = Part::Kind::Circle;
        read.points[0] = place(circle.center);
        read.pointCount = 1;
        read.radius = circle.radius * scale;
        break;
    }
    case b2_capsuleShape: {
        const b2Capsule capsule = b2Shape_GetCapsule(part);
        read.kind = Part::Kind::Capsule;
        read.points[0] = place(capsule.center1);
        read.points[1] = place(capsule.center2);
        read.pointCount = 2;
        read.radius = capsule.radius * scale;
        break;
    }
    case b2_segmentShape: {
        const b2Segment segment = b2Shape_GetSegment(part);
        read.kind = Part::Kind::Segment;
        read.points[0] = place(segment.point1);
        read.points[1] = place(segment.point2);
        read.pointCount = 2;
        break;
    }
    case b2_chainSegmentShape: {
        const b2Segment segment = b2Shape_GetChainSegment(part).segment;
        read.kind = Part::Kind::ChainSegment;
        read.points[0] = place(segment.point1);
        read.points[1] = place(segment.point2);
        read.pointCount = 2;
        break;
    }
    default: {
        const b2Polygon polygon = b2Shape_GetPolygon(part);
        read.kind = Part::Kind::Polygon;
        read.pointCount = static_cast<std::size_t>(polygon.count);
        read.radius = polygon.radius * scale;
        for (std::size_t index = 0; index < read.pointCount; ++index) {
            read.points[index] = place(polygon.vertices[index]);
            const b2Vec2 normal = b2RotateVector(transform.q, polygon.normals[index]);
            read.normals[index] = {normal.x, normal.y};
        }

        break;
    }
    }

    return read;
}

// The new parts stand beside the old ones until all of them are made, so a shape that does not build changes nothing.
void BodyParts2D::build() {
    const std::vector<b2ShapeId> replaced = read(id);
    try {
        buildParts();
    } catch (...) {
        std::vector<b2ShapeId> made = read(id);
        std::erase_if(made, [&replaced](b2ShapeId part) { return std::ranges::any_of(replaced, [part](b2ShapeId old) { return B2_ID_EQUALS(old, part); }); });
        destroyParts(made);
        throw;
    }

    destroyParts(replaced);
    b2Body_UpdateMassFromShapes(b2LoadBodyId(id));
}

void BodyParts2D::buildParts() {
    const physics2d::Simulation2D::BodyShape& record = simulation.bodyShapes.at(id);
    if (record.shape && record.shape->getKind() == CollisionShape2D::Kind::Compound) {
        const std::vector<CollisionShape2D::Child>& children = std::get<CollisionShape2D::Compound>(record.shape->getGeometry()).children;
        for (std::size_t index = 0; index < children.size(); ++index) {
            buildChild(children[index], static_cast<std::uint32_t>(index));
        }
    } else if (record.shape) {
        buildPart(*record.shape, {}, 0.0F, record.material, record.filter, record.sensor, std::nullopt);
    }
}

void BodyParts2D::buildChild(const CollisionShape2D::Child& child, std::uint32_t index) {
    const physics2d::Simulation2D::BodyShape& record = simulation.bodyShapes.at(id);
    const bool sensor = child.sensor.value_or(record.sensor);
    buildPart(*child.shape, child.position, child.rotation, child.material.value_or(record.material), child.filter.value_or(record.filter), sensor, index);
}

void BodyParts2D::buildPart(const CollisionShape2D& shape, math::Vec2 position, float rotation, const PhysicsMaterial2D& material, const CollisionFilter2D& filter, bool sensor, std::optional<std::uint32_t> child) {
    const float scale = simulation.getScale();
    const b2BodyId body = b2LoadBodyId(id);
    b2ShapeDef def = Converter2D::toShapeDef(material, filter, sensor, simulation.bodyShapes.at(id).events, scale);
    def.userData = Converter2D::toUserData(child);
    def.updateBodyMass = false;

    std::vector<b2ShapeId> parts;
    switch (shape.getKind()) {
    case CollisionShape2D::Kind::Circle:
    case CollisionShape2D::Kind::Box:
    case CollisionShape2D::Kind::Capsule:
        parts.push_back(create(body, def, *makeGeometry(shape, position, rotation, scale)));
        break;
    case CollisionShape2D::Kind::Segment: {
        const auto& segment = std::get<CollisionShape2D::Segment>(shape.getGeometry());
        const std::array<math::Vec2, 2> ends{segment.first, segment.second};
        const std::vector<b2Vec2> points = Converter2D::toLocalPoints(ends, position, rotation, scale);
        if (!(b2Distance(points[0], points[1]) > Converter2D::kLinearSlop)) {
            throw std::invalid_argument("A physics segment needs ends more than 0.005 meters apart.");
        }

        const b2Segment made{.point1 = points[0], .point2 = points[1]};
        parts.push_back(b2CreateSegmentShape(body, &def, &made));
        break;
    }
    case CollisionShape2D::Kind::Polygon:
        buildPolygon(shape, position, rotation, def, parts);
        break;
    case CollisionShape2D::Kind::Chain:
        buildChain(std::get<CollisionShape2D::Chain>(shape.getGeometry()), position, rotation, def, parts);
        break;
    case CollisionShape2D::Kind::Compound:
        throw std::invalid_argument("A child of a physics compound cannot be a compound.");
    }

    for (const b2ShapeId part : parts) {
        applyOneWay(part, material, rotation);
    }
}

// Box2D skips the pre-solve callback of a contact it recycles, so the contacts of a body with a one-way part never recycle, and the platform decides about each of them in every step.
void BodyParts2D::applyOneWay(b2ShapeId part, const PhysicsMaterial2D& material, float rotation) {
    if (material.oneWay) {
        simulation.oneWayShapes[b2StoreShapeId(part)] = {.direction = material.oneWay->getNormalized().rotated(rotation)};
        b2Body_EnableContactRecycling(b2LoadBodyId(id), false);
    } else {
        simulation.oneWayShapes.erase(b2StoreShapeId(part));
    }

    b2Shape_EnablePreSolveEvents(part, simulation.needsPreSolve(material.oneWay.has_value()));
}

std::optional<BodyParts2D::Geometry> BodyParts2D::makeGeometry(const CollisionShape2D& shape, math::Vec2 position, float rotation, float scale) {
    if (const auto* circle = std::get_if<CollisionShape2D::Circle>(&shape.getGeometry())) {
        return b2Circle{.center = Converter2D::toMeters(position, scale), .radius = circle->radius / scale};
    }

    if (const auto* box = std::get_if<CollisionShape2D::Box>(&shape.getGeometry())) {
        return b2MakeOffsetBox(box->size.x * 0.5F / scale, box->size.y * 0.5F / scale, Converter2D::toMeters(position, scale), b2MakeRot(rotation));
    }

    if (const auto* capsule = std::get_if<CollisionShape2D::Capsule>(&shape.getGeometry())) {
        const std::array<math::Vec2, 2> centers{capsule->first, capsule->second};
        const std::vector<b2Vec2> points = Converter2D::toLocalPoints(centers, position, rotation, scale);
        const float radius = capsule->radius / scale;
        if (b2Distance(points[0], points[1]) <= Converter2D::kLinearSlop) {
            return b2Circle{.center = b2Lerp(points[0], points[1], 0.5F), .radius = radius};
        }

        return b2Capsule{.center1 = points[0], .center2 = points[1], .radius = radius};
    }

    if (shape.getKind() != CollisionShape2D::Kind::Polygon || shape.getPieces().size() != 1) {
        return std::nullopt;
    }

    return makePolygon(shape.getPieces().front(), position, rotation, scale);
}

// A piece thinner than the collision margin of Box2D gives no polygon.
std::optional<b2Polygon> BodyParts2D::makePolygon(std::span<const math::Vec2> piece, math::Vec2 position, float rotation, float scale) {
    const std::vector<b2Vec2> corners = Converter2D::toLocalPoints(piece, position, rotation, scale);
    const b2Hull hull = b2ComputeHull(corners.data(), static_cast<int>(corners.size()));
    if (hull.count == 0) {
        return std::nullopt;
    }

    return b2MakePolygon(&hull, 0.0F);
}

b2ShapeId BodyParts2D::create(b2BodyId body, const b2ShapeDef& def, const Geometry& geometry) {
    if (const auto* circle = std::get_if<b2Circle>(&geometry)) {
        return b2CreateCircleShape(body, &def, circle);
    }

    if (const auto* capsule = std::get_if<b2Capsule>(&geometry)) {
        return b2CreateCapsuleShape(body, &def, capsule);
    }

    return b2CreatePolygonShape(body, &def, &std::get<b2Polygon>(geometry));
}

bool BodyParts2D::holds(b2ShapeId part, const Geometry& geometry) {
    const auto meets = [](b2Vec2 first, b2Vec2 second) { return first.x == second.x && first.y == second.y; };
    const b2ShapeType type = b2Shape_GetType(part);
    if (const auto* circle = std::get_if<b2Circle>(&geometry)) {
        const b2Circle held = type == b2_circleShape ? b2Shape_GetCircle(part) : b2Circle{};
        return type == b2_circleShape && meets(held.center, circle->center) && held.radius == circle->radius;
    }

    if (const auto* capsule = std::get_if<b2Capsule>(&geometry)) {
        const b2Capsule held = type == b2_capsuleShape ? b2Shape_GetCapsule(part) : b2Capsule{};
        return type == b2_capsuleShape && meets(held.center1, capsule->center1) && meets(held.center2, capsule->center2) && held.radius == capsule->radius;
    }

    if (type != b2_polygonShape) {
        return false;
    }

    const auto& polygon = std::get<b2Polygon>(geometry);
    const b2Polygon held = b2Shape_GetPolygon(part);
    return std::ranges::equal(std::span(held.vertices, static_cast<std::size_t>(held.count)), std::span(polygon.vertices, static_cast<std::size_t>(polygon.count)), meets);
}

// A box keeps its kind, whose corners Box2D lists from the one of the lowest coordinates on.
std::shared_ptr<const CollisionShape2D> BodyParts2D::toShape(b2ShapeId part, float scale) {
    if (b2Shape_GetType(part) == b2_circleShape) {
        const b2Circle circle = b2Shape_GetCircle(part);
        const math::Vec2 center = Converter2D::toPixels(circle.center, scale);
        if (center == math::Vec2{}) {
            return CollisionShape2D::make(CollisionShape2D::Circle{.radius = circle.radius * scale});
        }

        return CollisionShape2D::make(CollisionShape2D::Capsule{.first = center, .second = center, .radius = circle.radius * scale});
    }

    if (b2Shape_GetType(part) == b2_capsuleShape) {
        const b2Capsule capsule = b2Shape_GetCapsule(part);
        return CollisionShape2D::make(CollisionShape2D::Capsule{.first = Converter2D::toPixels(capsule.center1, scale), .second = Converter2D::toPixels(capsule.center2, scale), .radius = capsule.radius * scale});
    }

    const b2Polygon polygon = b2Shape_GetPolygon(part);
    const b2Vec2 corner = polygon.vertices[2];
    if (polygon.count == 4 && corner.x > 0.0F && corner.y > 0.0F && holds(part, b2MakeOffsetBox(corner.x, corner.y, b2Vec2_zero, b2Rot_identity))) {
        return CollisionShape2D::make(CollisionShape2D::Box{.size = {corner.x * 2.0F * scale, corner.y * 2.0F * scale}});
    }

    CollisionShape2D::Polygon outline;
    for (const b2Vec2 point : std::span(polygon.vertices, static_cast<std::size_t>(polygon.count))) {
        outline.points.push_back(Converter2D::toPixels(point, scale));
    }

    return CollisionShape2D::make(std::move(outline));
}

std::optional<b2ShapeId> BodyParts2D::findOnlyPart() const {
    const std::vector<b2ShapeId> parts = read(id);
    if (parts.size() != 1 || Converter2D::toChild(parts.front())) {
        return std::nullopt;
    }

    const b2ShapeType type = b2Shape_GetType(parts.front());
    const bool solid = type == b2_circleShape || type == b2_capsuleShape || type == b2_polygonShape;
    return solid ? std::optional(parts.front()) : std::nullopt;
}

bool BodyParts2D::reshape(const CollisionShape2D& shape) {
    const std::optional<b2ShapeId> part = findOnlyPart();
    const std::optional<Geometry> geometry = part ? makeGeometry(shape, {}, 0.0F, simulation.getScale()) : std::nullopt;
    if (!geometry) {
        return false;
    }

    if (holds(*part, *geometry)) {
        return true;
    }

    if (const auto* circle = std::get_if<b2Circle>(&*geometry)) {
        b2Shape_SetCircle(*part, circle);
    } else if (const auto* capsule = std::get_if<b2Capsule>(&*geometry)) {
        b2Shape_SetCapsule(*part, capsule);
    } else {
        b2Shape_SetPolygon(*part, &std::get<b2Polygon>(*geometry));
    }

    return true;
}

void BodyParts2D::readShape() {
    std::shared_ptr<const CollisionShape2D>& shape = simulation.bodyShapes.at(id).shape;
    const std::optional<b2ShapeId> part = findOnlyPart();
    const std::optional<Geometry> geometry = part && shape ? makeGeometry(*shape, {}, 0.0F, simulation.getScale()) : std::nullopt;
    if (geometry && !holds(*part, *geometry)) {
        shape = toShape(*part, simulation.getScale());
    }
}

void BodyParts2D::buildPolygon(const CollisionShape2D& shape, math::Vec2 position, float rotation, const b2ShapeDef& def, std::vector<b2ShapeId>& parts) {
    const float scale = simulation.getScale();
    const std::size_t first = parts.size();
    for (const std::vector<math::Vec2>& piece : shape.getPieces()) {
        if (const std::optional<b2Polygon> polygon = makePolygon(piece, position, rotation, scale)) {
            parts.push_back(b2CreatePolygonShape(b2LoadBodyId(id), &def, &*polygon));
        }
    }

    if (parts.size() == first) {
        throw std::invalid_argument("A physics polygon needs an outline wider than the collision margin of its world.");
    }
}

void BodyParts2D::buildChain(const CollisionShape2D::Chain& chain, math::Vec2 position, float rotation, const b2ShapeDef& shape, std::vector<b2ShapeId>& parts) {
    // Box2D needs every segment of a chain longer than its linear slop, so a point that close to the one before it merges into it, and so does the end of a loop that closes on its start.
    std::vector<b2Vec2> local;
    for (const b2Vec2 point : Converter2D::toLocalPoints(chain.points, position, rotation, simulation.getScale())) {
        if (local.empty() || b2Distance(local.back(), point) > Converter2D::kLinearSlop) {
            local.push_back(point);
        }
    }

    while (chain.loop && local.size() > 1 && b2Distance(local.front(), local.back()) <= Converter2D::kLinearSlop) {
        local.pop_back();
    }

    if (local.size() < (chain.loop ? 4U : 2U)) {
        throw std::invalid_argument("A physics chain needs at least four points for a loop and two for an open chain, each more than 0.005 meters from the one before it.");
    }

    b2ChainDef def = b2DefaultChainDef();
    def.points = local.data();
    def.pointCount = static_cast<int>(local.size());
    // Box2D smooths the contacts at the ends of an open chain with ghost points, which continue its first and last segments.
    if (!chain.loop) {
        def.ghost1 = b2Sub(b2MulSV(2.0F, local[0]), local[1]);
        def.ghost2 = b2Sub(b2MulSV(2.0F, local[local.size() - 1]), local[local.size() - 2]);
    }

    def.materials = &shape.material;
    def.materialCount = 1;
    def.filter = shape.filter;
    def.isLoop = chain.loop;
    def.enableSensorEvents = shape.enableSensorEvents;
    def.userData = shape.userData;
    const b2ChainId made = b2CreateChain(b2LoadBodyId(id), &def);

    std::vector<b2ShapeId> segments(static_cast<std::size_t>(b2Chain_GetSegmentCount(made)));
    b2Chain_GetSegments(made, segments.data(), static_cast<int>(segments.size()));
    for (const b2ShapeId segment : segments) {
        b2Shape_EnableContactEvents(segment, shape.enableContactEvents);
        b2Shape_EnableHitEvents(segment, shape.enableHitEvents);
        parts.push_back(segment);
    }
}

void BodyParts2D::destroy(std::uint32_t child) {
    std::vector<b2ShapeId> parts = read(id);
    std::erase_if(parts, [child](b2ShapeId part) { return Converter2D::toChild(part) != child; });
    destroyParts(parts);
}

// A chain goes as a whole once any of its segments is named.
void BodyParts2D::destroyParts(std::span<const b2ShapeId> parts) {
    std::vector<b2ChainId> chains;
    for (const b2ShapeId part : parts) {
        simulation.oneWayShapes.erase(b2StoreShapeId(part));
        if (b2Shape_GetType(part) != b2_chainSegmentShape) {
            b2DestroyShape(part, false);
            continue;
        }

        const b2ChainId chain = b2Shape_GetParentChain(part);
        if (std::ranges::none_of(chains, [chain](b2ChainId known) { return B2_ID_EQUALS(known, chain); })) {
            chains.push_back(chain);
        }
    }

    for (const b2ChainId chain : chains) {
        b2DestroyChain(chain);
    }
}

// The mass follows the parts only once a density changes, so a mass, a center or an inertia set by hand stays through every other setting.
void BodyParts2D::update() {
    const physics2d::Simulation2D::BodyShape& record = simulation.bodyShapes.at(id);
    const float scale = simulation.getScale();
    const std::vector<CollisionShape2D::Child> children = record.shape && record.shape->getKind() == CollisionShape2D::Kind::Compound ? std::get<CollisionShape2D::Compound>(record.shape->getGeometry()).children : std::vector<CollisionShape2D::Child>{};

    bool weighs = false;
    for (const b2ShapeId part : read(id)) {
        const std::optional<std::uint32_t> index = Converter2D::toChild(part);
        const CollisionShape2D::Child* child = index ? &children[*index] : nullptr;
        const PhysicsMaterial2D material = child != nullptr && child->material ? *child->material : record.material;
        const CollisionFilter2D filter = child != nullptr && child->filter ? *child->filter : record.filter;
        const float rotation = child != nullptr ? child->rotation : 0.0F;

        const b2SurfaceMaterial surface = Converter2D::toSurfaceMaterial(material, scale);
        b2Shape_SetSurfaceMaterial(part, &surface);
        weighs = weighs || b2Shape_GetDensity(part) != material.density;
        b2Shape_SetDensity(part, material.density, false);
        b2Shape_SetFilter(part, Converter2D::toFilter(filter));
        b2Shape_EnableContactEvents(part, record.events.contact);
        b2Shape_EnableHitEvents(part, record.events.hit);
        b2Shape_EnableSensorEvents(part, record.events.sensor);

        applyOneWay(part, material, rotation);
    }

    if (weighs) {
        b2Body_UpdateMassFromShapes(b2LoadBodyId(id));
    }
}

std::vector<Body2D::Outline> BodyParts2D::getOutlines(std::uint64_t body, float scale) {
    const b2Transform transform = b2Body_GetTransform(b2LoadBodyId(body));
    std::vector<Body2D::Outline> outlines;
    std::vector<b2ChainId> chains;
    for (const b2ShapeId part : read(body)) {
        if (b2Shape_GetType(part) != b2_chainSegmentShape) {
            outlines.push_back(getPartOutline(part, transform, scale));
            continue;
        }

        const b2ChainId chain = b2Shape_GetParentChain(part);
        if (std::ranges::none_of(chains, [chain](b2ChainId known) { return B2_ID_EQUALS(known, chain); })) {
            chains.push_back(chain);
            outlines.push_back(getChainOutline(chain, transform, scale));
        }
    }

    return outlines;
}

Body2D::Outline BodyParts2D::getPartOutline(b2ShapeId part, const b2Transform& transform, float scale) {
    Body2D::Outline outline;
    switch (b2Shape_GetType(part)) {
    case b2_polygonShape: {
        const b2Polygon polygon = b2Shape_GetPolygon(part);
        for (int index = 0; index < polygon.count; ++index) {
            outline.points.push_back(Converter2D::toPixels(b2TransformPoint(transform, polygon.vertices[index]), scale));
        }

        outline.closed = true;
        return outline;
    }
    case b2_segmentShape: {
        const b2Segment segment = b2Shape_GetSegment(part);
        outline.points = {Converter2D::toPixels(b2TransformPoint(transform, segment.point1), scale), Converter2D::toPixels(b2TransformPoint(transform, segment.point2), scale)};
        return outline;
    }
    case b2_circleShape: {
        const b2Circle circle = b2Shape_GetCircle(part);
        const math::Vec2 center = Converter2D::toPixels(b2TransformPoint(transform, circle.center), scale);
        const float radius = circle.radius * scale;
        const int steps = std::clamp(static_cast<int>(radius * 0.5F), kMinimumTurnSteps, kMaximumTurnSteps);
        for (int step = 0; step < steps; ++step) {
            outline.points.push_back(center + math::Vec2::fromAngle(math::Math::kTau * static_cast<float>(step) / static_cast<float>(steps), radius));
        }

        outline.closed = true;
        return outline;
    }
    default:
        return getCapsuleOutline(b2Shape_GetCapsule(part), transform, scale);
    }
}

// A capsule runs around its far end and back around its near end, and the closing of the outline draws its straight sides.
Body2D::Outline BodyParts2D::getCapsuleOutline(const b2Capsule& capsule, const b2Transform& transform, float scale) {
    const math::Vec2 first = Converter2D::toPixels(b2TransformPoint(transform, capsule.center1), scale);
    const math::Vec2 second = Converter2D::toPixels(b2TransformPoint(transform, capsule.center2), scale);
    const float radius = capsule.radius * scale;
    const int halfSteps = std::clamp(static_cast<int>(radius * 0.5F), kMinimumTurnSteps, kMaximumTurnSteps) / 2;
    const float axis = (second - first).getAngle();

    Body2D::Outline outline{.closed = true};
    for (const auto& [center, start] : {std::pair{second, axis - math::Math::kHalfPi}, std::pair{first, axis + math::Math::kHalfPi}}) {
        for (int step = 0; step <= halfSteps; ++step) {
            outline.points.push_back(center + math::Vec2::fromAngle(start + math::Math::kPi * static_cast<float>(step) / static_cast<float>(halfSteps), radius));
        }
    }

    return outline;
}

// The segments of a chain follow each other, and those of a loop end where the first one starts.
Body2D::Outline BodyParts2D::getChainOutline(b2ChainId chain, const b2Transform& transform, float scale) {
    std::vector<b2ShapeId> segments(static_cast<std::size_t>(b2Chain_GetSegmentCount(chain)));
    b2Chain_GetSegments(chain, segments.data(), static_cast<int>(segments.size()));

    Body2D::Outline outline;
    for (const b2ShapeId segment : segments) {
        const b2Segment ends = b2Shape_GetChainSegment(segment).segment;
        if (outline.points.empty()) {
            outline.points.push_back(Converter2D::toPixels(b2TransformPoint(transform, ends.point1), scale));
        }

        outline.points.push_back(Converter2D::toPixels(b2TransformPoint(transform, ends.point2), scale));
    }

    if (outline.points.size() > 2 && outline.points.front() == outline.points.back()) {
        outline.points.pop_back();
        outline.closed = true;
    }

    return outline;
}

void BodyParts2D::renumber(std::uint32_t removed) {
    for (const b2ShapeId part : read(id)) {
        const std::optional<std::uint32_t> child = Converter2D::toChild(part);
        if (child && *child > removed) {
            b2Shape_SetUserData(part, Converter2D::toUserData(*child - 1U));
        }
    }
}

} // namespace haylen::physics2d::box2d
