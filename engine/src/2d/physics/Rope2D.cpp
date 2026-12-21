#include "haylen/2d/physics/Rope2D.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>

#include "haylen/2d/physics/World2D.hpp"

namespace haylen::physics2d {

Rope2D Rope2D::create(World2D& world, const Options& options) {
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

void Rope2D::build(World2D& world, const Options& options) {
    const math::Vec2 span = options.end - options.start;
    const math::Vec2 direction = span.getNormalized();
    const float angle = span.getAngle();
    segmentLength = span.getLength() / static_cast<float>(options.segments);
    const float radius = options.thickness * 0.5F;
    const Material2D material{.density = options.density, .friction = options.friction};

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
            joints.push_back(world.addJoint(Joint2D::Type::Revolute, bodies[bodies.size() - 2], body, {.anchorA = center - direction * (segmentLength * 0.5F)}));
        }
    }

    // clang-format off
    const auto attach = [&](std::optional<Body2D> holder, bool pinned, math::Vec2 point, Body2D segment) {
        if (!holder && pinned) {
            holder = anchors.emplace_back(world.addBody({.type = Body2D::Type::Static, .position = point}));
        }

        if (holder) {
            joints.push_back(world.addJoint(Joint2D::Type::Revolute, *holder, segment, {.anchorA = point}));
        }

        return holder.value_or(segment);
    };
    // clang-format on
    const Body2D first = attach(options.startBody, options.pinStart, options.start, bodies.front());
    const Body2D last = attach(options.endBody, options.pinEnd, options.end, bodies.back());

    // A spring without stiffness leaves the joint slack below its length, and the limit stops it at the length of the rope until a link of the rope goes.
    if (options.limitLength && first != last) {
        const float length = span.getLength();
        const Joint2D limit = world.addJoint(Joint2D::Type::Distance, first, last, {.anchorA = options.start, .anchorB = options.end, .enableLimit = true, .upper = length, .enableSpring = true, .length = length});
        world.tieToChain(limit, joints);
        joints.push_back(limit);
    }
}

Rope2D Rope2D::createBridge(World2D& world, Options options) {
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

    for (Body2D& anchor : anchors) {
        anchor.destroy();
    }

    bodies.clear();
    anchors.clear();
    joints.clear();
}

} // namespace haylen::physics2d
