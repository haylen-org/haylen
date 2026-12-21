#include "haylen/2d/physics/BodyOccluders2D.hpp"

#include <box2d/box2d.h>

#include <utility>

#include "2d/physics/Box2DConverter.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/Shape.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::physics2d {

std::vector<lighting2d::Occluder> BodyOccluders2D::build(const PhysicsWorld2D& world, const Body2D& body) {
    const float scale = world.getPixelsPerMeter();
    const auto pixels = [scale](b2Vec2 value) { return Box2DConverter::toPixels(value, scale); };
    const lighting2d::Occluder placed{.position = body.getPosition(), .rotation = body.getRotation()};

    std::vector<lighting2d::Occluder> occluders;
    for (const Shape& shape : body.getShapes()) {
        const b2ShapeId id = b2LoadShapeId(shape.getId());
        lighting2d::Occluder occluder = placed;
        switch (b2Shape_GetType(id)) {
        case b2_polygonShape: {
            const b2Polygon polygon = b2Shape_GetPolygon(id);
            for (int index = 0; index < polygon.count; ++index) {
                occluder.points.push_back(pixels(polygon.vertices[index]));
            }

            break;
        }
        case b2_circleShape: {
            const b2Circle circle = b2Shape_GetCircle(id);
            for (int index = 0; index < kCurveSegments; ++index) {
                occluder.points.push_back(pixels(circle.center) + math::Vec2::fromAngle(math::Math::kTau * static_cast<float>(index) / static_cast<float>(kCurveSegments), circle.radius * scale));
            }

            break;
        }
        case b2_capsuleShape: {
            // Each cap is half a circle around its center, turned away from the other center.
            const b2Capsule capsule = b2Shape_GetCapsule(id);
            const math::Vec2 first = pixels(capsule.center1);
            const math::Vec2 second = pixels(capsule.center2);
            const float facing = (second - first).getAngle();
            const int half = kCurveSegments / 2;
            for (int index = 0; index <= half; ++index) {
                occluder.points.push_back(second + math::Vec2::fromAngle(facing - math::Math::kHalfPi + math::Math::kPi * static_cast<float>(index) / static_cast<float>(half), capsule.radius * scale));
            }

            for (int index = 0; index <= half; ++index) {
                occluder.points.push_back(first + math::Vec2::fromAngle(facing + math::Math::kHalfPi + math::Math::kPi * static_cast<float>(index) / static_cast<float>(half), capsule.radius * scale));
            }

            break;
        }
        case b2_segmentShape: {
            const b2Segment segment = b2Shape_GetSegment(id);
            occluder.points = {pixels(segment.point1), pixels(segment.point2)};
            occluder.closed = false;
            break;
        }
        case b2_chainSegmentShape: {
            // The segments of a chain come one after another, so each one extends the chain the previous one started.
            const b2Segment segment = b2Shape_GetChainSegment(id).segment;
            const math::Vec2 from = pixels(segment.point1);
            const math::Vec2 to = pixels(segment.point2);
            if (!occluders.empty() && !occluders.back().closed && occluders.back().points.back() == from) {
                occluders.back().points.push_back(to);
                continue;
            }

            if (!occluders.empty() && !occluders.back().closed && occluders.back().points.front() == to) {
                occluders.back().points.insert(occluders.back().points.begin(), from);
                continue;
            }

            occluder.points = {from, to};
            occluder.closed = false;
            break;
        }
        default:
            continue;
        }

        occluders.push_back(std::move(occluder));
    }

    // A chain that returns to its start is a loop.
    for (lighting2d::Occluder& occluder : occluders) {
        if (!occluder.closed && occluder.points.size() > 3 && occluder.points.front() == occluder.points.back()) {
            occluder.points.pop_back();
            occluder.closed = true;
        }
    }

    return occluders;
}

} // namespace haylen::physics2d
