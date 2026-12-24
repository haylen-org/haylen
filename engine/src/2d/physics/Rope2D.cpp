#include "haylen/2d/physics/Rope2D.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>

#include "haylen/2d/physics/PhysicsWorld2D.hpp"

namespace haylen::physics2d {

Rope2D Rope2D::create(PhysicsWorld2D& world, const Options& options) {
    if (options.segments < 1 || options.segments > kMaxSegments || (options.end - options.start).isZero() || options.thickness <= 0.0F) {
        throw std::invalid_argument("A rope needs from 1 to " + std::to_string(kMaxSegments) + " segments, two distinct ends and a positive thickness.");
    }

    // A rope that fails halfway, such as on a bad material or an end body of another world, leaves no bodies behind.
    Rope2D rope;
    try {
        rope.build(world, options);
    } catch (...) {
        rope.destroy();
        throw;
    }

    return rope;
}

void Rope2D::build(PhysicsWorld2D& world, const Options& options) {
    const math::Vec2 span = options.end - options.start;
    const math::Vec2 direction = span.getNormalized();
    const float angle = span.getAngle();
    segmentLength = span.getLength() / static_cast<float>(options.segments);
    const float radius = options.thickness * 0.5F;
    const PhysicsMaterial2D material{.density = options.density, .friction = options.friction};

    // Every segment shares one shape, and capsules shorter than their own thickness become circles.
    const float reach = segmentLength * 0.5F - radius;
    std::shared_ptr<const CollisionShape2D> shape;
    if (options.planks) {
        shape = CollisionShape2D::make(CollisionShape2D::Box{.size = {segmentLength, options.thickness}});
    } else if (reach > 0.0F) {
        shape = CollisionShape2D::make(CollisionShape2D::Capsule{.first = {-reach, 0.0F}, .second = {reach, 0.0F}, .radius = radius});
    } else {
        shape = CollisionShape2D::make(CollisionShape2D::Circle{.radius = radius});
    }

    for (int index = 0; index < options.segments; ++index) {
        const math::Vec2 center = options.start + direction * (segmentLength * (static_cast<float>(index) + 0.5F));
        const Body2D body = bodies.emplace_back(world.addBody({.shape = shape, .material = material, .filter = options.filter, .position = center, .rotation = angle, .linearDamping = options.linearDamping, .angularDamping = options.angularDamping}));

        if (bodies.size() > 1) {
            joints.push_back(world.addJoint(Joint2D::Type::Hinge, bodies[bodies.size() - 2], body, {.point = center - direction * (segmentLength * 0.5F)}));
        }
    }

    // Returns what holds an end: its body, nothing for an end that the world holds, or the segment itself for a free end.
    // clang-format off
    const auto attach = [&](std::optional<Body2D> holder, bool pinned, math::Vec2 point, Body2D segment) -> std::optional<Body2D> {
        if (holder) {
            joints.push_back(world.addJoint(Joint2D::Type::Hinge, *holder, segment, {.point = point}));
            return holder;
        }

        if (pinned) {
            joints.push_back(world.addJoint(Joint2D::Type::Hinge, segment, std::nullopt, {.point = point}));
            return std::nullopt;
        }

        return segment;
    };
    // clang-format on
    const std::optional<Body2D> first = attach(options.startBody, options.pinStart, options.start, bodies.front());
    const std::optional<Body2D> last = attach(options.endBody, options.pinEnd, options.end, bodies.back());

    // A distance joint with limits stays slack below its length, and stops the rope at its length until a link of the rope goes. An end that the world holds keeps the limit in the world.
    if (options.limitLength && (first || last) && first != last) {
        const float length = span.getLength();
        const Body2D& held = first ? *first : *last;
        const Joint2D::Options slack{.point = first ? options.start : options.end, .secondPoint = first ? options.end : options.start, .lower = 0.0F, .upper = length, .restLength = length};
        const Joint2D limit = world.addJoint(Joint2D::Type::Distance, held, first ? last : std::nullopt, slack);
        world.tieToChain(limit, joints);
        joints.push_back(limit);
    }
}

Rope2D Rope2D::createBridge(PhysicsWorld2D& world, Options options) {
    options.planks = true;
    options.pinStart = true;
    options.pinEnd = true;
    return create(world, options);
}

bool Rope2D::isValid() const noexcept {
    return !bodies.empty() && std::all_of(bodies.begin(), bodies.end(), [](const Body2D& body) { return body.isValid(); });
}

std::vector<Rope2D::Segment> Rope2D::getSegments() const {
    std::vector<Segment> segments;
    segments.reserve(bodies.size());
    for (const Body2D& body : bodies) {
        segments.push_back({body.getPosition(), body.getRotation(), segmentLength});
    }

    return segments;
}

std::vector<math::Vec2> Rope2D::getPoints() const {
    std::vector<math::Vec2> points;
    points.reserve(bodies.size() + 1);
    for (const Body2D& body : bodies) {
        const math::Vec2 half = math::Vec2::fromAngle(body.getRotation(), segmentLength * 0.5F);
        if (points.empty()) {
            points.push_back(body.getPosition() - half);
        }

        points.push_back(body.getPosition() + half);
    }

    return points;
}

void Rope2D::destroy() {
    for (Body2D& body : bodies) {
        body.destroy();
    }

    bodies.clear();
    joints.clear();
}

} // namespace haylen::physics2d
