#include "2d/physics/BodyParts2D.hpp"

#include <algorithm>
#include <array>
#include <stdexcept>

#include "2d/physics/Box2DConverter.hpp"
#include "haylen/2d/physics/World2D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::physics2d {

BodyParts2D::BodyParts2D(World2D& owner, std::uint64_t body) noexcept : world(owner), id(body) {}

std::vector<b2ShapeId> BodyParts2D::read(std::uint64_t body) {
    const b2BodyId loaded = b2LoadBodyId(body);
    std::vector<b2ShapeId> parts(static_cast<std::size_t>(b2Body_GetShapeCount(loaded)));
    b2Body_GetShapes(loaded, parts.data(), static_cast<int>(parts.size()));
    return parts;
}

void BodyParts2D::build() {
    destroy(std::nullopt);

    const World2D::BodyShape& record = world.bodyShapes.at(id);
    if (record.shape && record.shape->getKind() == CollisionShape2D::Kind::Compound) {
        const std::vector<CollisionShape2D::Child>& children = std::get<CollisionShape2D::Compound>(record.shape->getGeometry()).children;
        for (std::size_t index = 0; index < children.size(); ++index) {
            buildChild(children[index], static_cast<std::uint32_t>(index));
        }
    } else if (record.shape) {
        buildPart(*record.shape, {}, 0.0F, record.material, record.filter, record.sensor, std::nullopt);
    }

    b2Body_UpdateMassFromShapes(b2LoadBodyId(id));
}

void BodyParts2D::buildChild(const CollisionShape2D::Child& child, std::uint32_t index) {
    const World2D::BodyShape& record = world.bodyShapes.at(id);
    const bool sensor = child.sensor.value_or(record.sensor);
    if (sensor && child.shape->getKind() == CollisionShape2D::Kind::Chain) {
        throw std::invalid_argument("A physics chain cannot be a sensor.");
    }

    buildPart(*child.shape, child.position, child.rotation, child.material.value_or(record.material), child.filter.value_or(record.filter), sensor, index);
}

void BodyParts2D::buildPart(const CollisionShape2D& shape, math::Vec2 position, float rotation, const Material2D& material, const CollisionFilter2D& filter, bool sensor, std::optional<std::uint32_t> child) {
    const float scale = world.getPixelsPerMeter();
    const b2BodyId body = b2LoadBodyId(id);
    b2ShapeDef def = Box2DConverter::toShapeDef(material, filter, sensor, world.bodyShapes.at(id).events, scale);
    def.userData = Box2DConverter::toUserData(child);
    def.updateBodyMass = false;

    std::vector<b2ShapeId> parts;
    switch (shape.getKind()) {
    case CollisionShape2D::Kind::Circle: {
        const b2Circle circle{.center = Box2DConverter::toMeters(position, scale), .radius = std::get<CollisionShape2D::Circle>(shape.getGeometry()).radius / scale};
        parts.push_back(b2CreateCircleShape(body, &def, &circle));
        break;
    }
    case CollisionShape2D::Kind::Box: {
        const math::Vec2 size = std::get<CollisionShape2D::Box>(shape.getGeometry()).size;
        const b2Polygon box = b2MakeOffsetBox(size.x * 0.5F / scale, size.y * 0.5F / scale, Box2DConverter::toMeters(position, scale), b2MakeRot(rotation));
        parts.push_back(b2CreatePolygonShape(body, &def, &box));
        break;
    }
    case CollisionShape2D::Kind::Capsule: {
        const auto& capsule = std::get<CollisionShape2D::Capsule>(shape.getGeometry());
        const std::array<math::Vec2, 2> centers{capsule.first, capsule.second};
        const std::vector<b2Vec2> points = Box2DConverter::toLocalPoints(centers, position, rotation, scale);
        const b2Capsule made{.center1 = points[0], .center2 = points[1], .radius = capsule.radius / scale};
        parts.push_back(b2CreateCapsuleShape(body, &def, &made));
        break;
    }
    case CollisionShape2D::Kind::Segment: {
        const auto& segment = std::get<CollisionShape2D::Segment>(shape.getGeometry());
        const std::array<math::Vec2, 2> ends{segment.first, segment.second};
        const std::vector<b2Vec2> points = Box2DConverter::toLocalPoints(ends, position, rotation, scale);
        if (!(b2Distance(points[0], points[1]) > Box2DConverter::kLinearSlop)) {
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
        if (material.oneWay) {
            world.oneWayShapes[b2StoreShapeId(part)] = {.direction = material.oneWay->getNormalized().rotated(rotation)};
        }

        b2Shape_EnablePreSolveEvents(part, world.needsPreSolve(material.oneWay.has_value()));
    }
}

// Pieces thinner than the collision margin of Box2D add nothing to the collision.
void BodyParts2D::buildPolygon(const CollisionShape2D& shape, math::Vec2 position, float rotation, const b2ShapeDef& def, std::vector<b2ShapeId>& parts) {
    const float scale = world.getPixelsPerMeter();
    const std::size_t first = parts.size();
    for (const std::vector<math::Vec2>& piece : shape.getPieces()) {
        const std::vector<b2Vec2> corners = Box2DConverter::toLocalPoints(piece, position, rotation, scale);
        const b2Hull hull = b2ComputeHull(corners.data(), static_cast<int>(corners.size()));
        if (hull.count == 0) {
            continue;
        }

        const b2Polygon polygon = b2MakePolygon(&hull, 0.0F);
        parts.push_back(b2CreatePolygonShape(b2LoadBodyId(id), &def, &polygon));
    }

    if (parts.size() == first) {
        throw std::invalid_argument("A physics polygon needs an outline wider than the collision margin of its world.");
    }
}

void BodyParts2D::buildChain(const CollisionShape2D::Chain& chain, math::Vec2 position, float rotation, const b2ShapeDef& shape, std::vector<b2ShapeId>& parts) {
    // Box2D needs every segment of a chain longer than its linear slop, so a point that close to the one before it merges into it, and so does the end of a loop that closes on its start.
    std::vector<b2Vec2> local;
    for (const b2Vec2 point : Box2DConverter::toLocalPoints(chain.points, position, rotation, world.getPixelsPerMeter())) {
        if (local.empty() || b2Distance(local.back(), point) > Box2DConverter::kLinearSlop) {
            local.push_back(point);
        }
    }

    while (chain.loop && local.size() > 1 && b2Distance(local.front(), local.back()) <= Box2DConverter::kLinearSlop) {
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

// A chain goes as a whole once any of its segments is named.
void BodyParts2D::destroy(std::optional<std::uint32_t> child) {
    std::vector<b2ChainId> chains;
    for (const b2ShapeId part : read(id)) {
        if (child && Box2DConverter::toChild(part) != child) {
            continue;
        }

        world.oneWayShapes.erase(b2StoreShapeId(part));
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

void BodyParts2D::update() {
    const World2D::BodyShape& record = world.bodyShapes.at(id);
    const float scale = world.getPixelsPerMeter();
    const std::vector<CollisionShape2D::Child> children = record.shape && record.shape->getKind() == CollisionShape2D::Kind::Compound ? std::get<CollisionShape2D::Compound>(record.shape->getGeometry()).children : std::vector<CollisionShape2D::Child>{};

    for (const b2ShapeId part : read(id)) {
        const std::optional<std::uint32_t> index = Box2DConverter::toChild(part);
        const CollisionShape2D::Child* child = index ? &children[*index] : nullptr;
        const Material2D material = child != nullptr && child->material ? *child->material : record.material;
        const CollisionFilter2D filter = child != nullptr && child->filter ? *child->filter : record.filter;
        const float rotation = child != nullptr ? child->rotation : 0.0F;

        const b2SurfaceMaterial surface = Box2DConverter::toSurfaceMaterial(material, scale);
        b2Shape_SetSurfaceMaterial(part, &surface);
        b2Shape_SetDensity(part, material.density, false);
        b2Shape_SetFilter(part, Box2DConverter::toFilter(filter));
        b2Shape_EnableContactEvents(part, record.events.contact);
        b2Shape_EnableHitEvents(part, record.events.hit);
        b2Shape_EnableSensorEvents(part, record.events.sensor);

        if (material.oneWay) {
            world.oneWayShapes[b2StoreShapeId(part)] = {.direction = material.oneWay->getNormalized().rotated(rotation)};
        } else {
            world.oneWayShapes.erase(b2StoreShapeId(part));
        }

        b2Shape_EnablePreSolveEvents(part, world.needsPreSolve(material.oneWay.has_value()));
    }

    b2Body_UpdateMassFromShapes(b2LoadBodyId(id));
}

std::vector<Body2D::Outline> BodyParts2D::getOutlines() const {
    std::vector<Body2D::Outline> outlines;
    std::vector<b2ChainId> chains;
    for (const b2ShapeId part : read(id)) {
        if (b2Shape_GetType(part) != b2_chainSegmentShape) {
            outlines.push_back(getPartOutline(part));
            continue;
        }

        const b2ChainId chain = b2Shape_GetParentChain(part);
        if (std::ranges::none_of(chains, [chain](b2ChainId known) { return B2_ID_EQUALS(known, chain); })) {
            chains.push_back(chain);
            outlines.push_back(getChainOutline(chain));
        }
    }

    return outlines;
}

Body2D::Outline BodyParts2D::getPartOutline(b2ShapeId part) const {
    const b2Transform transform = b2Body_GetTransform(b2LoadBodyId(id));
    const float scale = world.getPixelsPerMeter();
    Body2D::Outline outline;
    switch (b2Shape_GetType(part)) {
    case b2_polygonShape: {
        const b2Polygon polygon = b2Shape_GetPolygon(part);
        for (int index = 0; index < polygon.count; ++index) {
            outline.points.push_back(Box2DConverter::toPixels(b2TransformPoint(transform, polygon.vertices[index]), scale));
        }

        outline.closed = true;
        return outline;
    }
    case b2_segmentShape: {
        const b2Segment segment = b2Shape_GetSegment(part);
        outline.points = {Box2DConverter::toPixels(b2TransformPoint(transform, segment.point1), scale), Box2DConverter::toPixels(b2TransformPoint(transform, segment.point2), scale)};
        return outline;
    }
    case b2_circleShape: {
        const b2Circle circle = b2Shape_GetCircle(part);
        const math::Vec2 center = Box2DConverter::toPixels(b2TransformPoint(transform, circle.center), scale);
        const float radius = circle.radius * scale;
        const int steps = std::clamp(static_cast<int>(radius * 0.5F), kMinimumTurnSteps, kMaximumTurnSteps);
        for (int step = 0; step < steps; ++step) {
            outline.points.push_back(center + math::Vec2::fromAngle(math::Math::kTau * static_cast<float>(step) / static_cast<float>(steps), radius));
        }

        outline.closed = true;
        return outline;
    }
    default:
        return getCapsuleOutline(b2Shape_GetCapsule(part), transform);
    }
}

// A capsule runs around its far end and back around its near end, and the closing of the outline draws its straight sides.
Body2D::Outline BodyParts2D::getCapsuleOutline(const b2Capsule& capsule, const b2Transform& transform) const {
    const float scale = world.getPixelsPerMeter();
    const math::Vec2 first = Box2DConverter::toPixels(b2TransformPoint(transform, capsule.center1), scale);
    const math::Vec2 second = Box2DConverter::toPixels(b2TransformPoint(transform, capsule.center2), scale);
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
Body2D::Outline BodyParts2D::getChainOutline(b2ChainId chain) const {
    const b2Transform transform = b2Body_GetTransform(b2LoadBodyId(id));
    const float scale = world.getPixelsPerMeter();
    std::vector<b2ShapeId> segments(static_cast<std::size_t>(b2Chain_GetSegmentCount(chain)));
    b2Chain_GetSegments(chain, segments.data(), static_cast<int>(segments.size()));

    Body2D::Outline outline;
    for (const b2ShapeId segment : segments) {
        const b2Segment ends = b2Shape_GetChainSegment(segment).segment;
        if (outline.points.empty()) {
            outline.points.push_back(Box2DConverter::toPixels(b2TransformPoint(transform, ends.point1), scale));
        }

        outline.points.push_back(Box2DConverter::toPixels(b2TransformPoint(transform, ends.point2), scale));
    }

    if (outline.points.size() > 2 && outline.points.front() == outline.points.back()) {
        outline.points.pop_back();
        outline.closed = true;
    }

    return outline;
}

void BodyParts2D::renumber(std::uint32_t removed) {
    for (const b2ShapeId part : read(id)) {
        const std::optional<std::uint32_t> child = Box2DConverter::toChild(part);
        if (child && *child > removed) {
            b2Shape_SetUserData(part, Box2DConverter::toUserData(*child - 1U));
        }
    }
}

} // namespace haylen::physics2d
