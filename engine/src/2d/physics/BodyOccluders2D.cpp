#include "haylen/2d/physics/BodyOccluders2D.hpp"

#include <cstddef>
#include <utility>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::physics2d {

std::vector<lighting2d::Occluder2D> BodyOccluders2D::build(const PhysicsWorld2D& world, const Body2D& body) {
    const lighting2d::Occluder2D placed{.position = body.getPosition(), .rotation = body.getRotation()};
    std::vector<Simulation2D::Part> parts;
    world.getSimulation().readParts(body.getId(), Simulation2D::Space::Body, parts);

    std::vector<lighting2d::Occluder2D> occluders;
    for (const Simulation2D::Part& part : parts) {
        lighting2d::Occluder2D occluder = placed;
        switch (part.kind) {
        case Simulation2D::Part::Kind::Polygon:
            occluder.points.assign(part.points.begin(), part.points.begin() + static_cast<std::ptrdiff_t>(part.pointCount));
            break;
        case Simulation2D::Part::Kind::Circle:
            for (int index = 0; index < kCurveSegments; ++index) {
                occluder.points.push_back(part.points[0] + math::Vec2::fromAngle(math::Math::kTau * static_cast<float>(index) / static_cast<float>(kCurveSegments), part.radius));
            }

            break;
        case Simulation2D::Part::Kind::Capsule: {
            // Each cap is half a circle around its center, turned away from the other center.
            const math::Vec2 first = part.points[0];
            const math::Vec2 second = part.points[1];
            const float facing = (second - first).getAngle();
            const int half = kCurveSegments / 2;
            for (int index = 0; index <= half; ++index) {
                occluder.points.push_back(second + math::Vec2::fromAngle(facing - math::Math::kHalfPi + math::Math::kPi * static_cast<float>(index) / static_cast<float>(half), part.radius));
            }

            for (int index = 0; index <= half; ++index) {
                occluder.points.push_back(first + math::Vec2::fromAngle(facing + math::Math::kHalfPi + math::Math::kPi * static_cast<float>(index) / static_cast<float>(half), part.radius));
            }

            break;
        }
        case Simulation2D::Part::Kind::Segment:
            occluder.points = {part.points[0], part.points[1]};
            occluder.closed = false;
            break;
        case Simulation2D::Part::Kind::ChainSegment: {
            // The segments of a chain come one after another, so each one extends the chain the previous one started.
            const math::Vec2 from = part.points[0];
            const math::Vec2 to = part.points[1];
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
        }

        occluders.push_back(std::move(occluder));
    }

    // A chain that returns to its start is a loop.
    for (lighting2d::Occluder2D& occluder : occluders) {
        if (!occluder.closed && occluder.points.size() > 3 && occluder.points.front() == occluder.points.back()) {
            occluder.points.pop_back();
            occluder.closed = true;
        }
    }

    return occluders;
}

} // namespace haylen::physics2d
