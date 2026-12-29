#include "haylen/2d/physics/Fracture2D.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>

#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Polygon2D.hpp"
#include "haylen/math/PolygonSampler2D.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Voronoi2D.hpp"

namespace haylen::physics2d {

std::vector<std::vector<std::vector<math::Vec2>>> Fracture2D::splitPolygon(std::span<const std::vector<math::Vec2>> shape, const Options& options) {
    if (options.pieces < 1 || options.pieces > kMaxPieces) {
        throw std::invalid_argument("A fracture makes from 1 to " + std::to_string(kMaxPieces) + " pieces.");
    }

    const std::vector<std::vector<math::Vec2>> outlines = math::Polygon2D::unite(shape);
    if (outlines.empty()) {
        return {};
    }

    // Sites near the impact point come from a distance that shrinks quadratically, and sites that miss the shape fall back to a uniform point inside it.
    const math::PolygonSampler2D sampler(outlines);
    const math::Rect2D bounds = sampler.getBounds();
    const float reach = std::max(bounds.width, bounds.height) * 0.5F;
    math::Random random(options.seed);
    std::vector<math::Vec2> sites;
    for (int piece = 0; piece < options.pieces; ++piece) {
        math::Vec2 site = sampler.getRandomPoint(random);
        if (options.impact) {
            const float share = random.nextFloat();
            const float distance = reach * share * random.nextFloat();
            const math::Vec2 near = *options.impact + math::Vec2::fromAngle(random.range(0.0F, math::Math::kTau), distance);
            site = sampler.contains(near) ? near : site;
        }

        sites.push_back(site);
    }

    // A cell can cut a concave shape into separate islands, and every island becomes a piece with the holes inside it.
    const math::Voronoi2D voronoi(sites, bounds.expanded(1.0F));
    std::vector<std::vector<std::vector<math::Vec2>>> pieces;
    for (const std::vector<math::Vec2>& cell : voronoi.getCells()) {
        if (cell.empty()) {
            continue;
        }

        const std::vector<std::vector<math::Vec2>> cells{cell};
        const std::vector<std::vector<math::Vec2>> parts = math::Polygon2D::intersect(outlines, cells);
        for (const std::vector<math::Vec2>& outer : parts) {
            if (math::Geometry2D::signedArea(outer) <= 0.0F) {
                continue;
            }

            std::vector<std::vector<math::Vec2>> piece{outer};
            for (const std::vector<math::Vec2>& hole : parts) {
                if (math::Geometry2D::signedArea(hole) < 0.0F && math::Geometry2D::contains(outer, hole.front())) {
                    piece.push_back(hole);
                }
            }

            if (math::Polygon2D::getArea(piece) >= options.minPieceArea) {
                pieces.push_back(std::move(piece));
            }
        }
    }

    return pieces;
}

std::vector<Body2D> Fracture2D::fracture(Body2D body, const Options& options) {
    const math::Vec2 position = body.getPosition();
    const float rotation = body.getRotation();
    PhysicsWorld2D& world = *body.getWorld();
    const Simulation2D& simulation = world.getSimulation();

    // The polygons of the body, in its local frame, whose pieces take the material and filter of the body. The sensor parts of a solid body are no matter that breaks.
    std::vector<Simulation2D::Part> polygons;
    simulation.readParts(body.getId(), Simulation2D::Space::Body, polygons);
    std::vector<std::vector<math::Vec2>> outlines;
    for (const Simulation2D::Part& part : polygons) {
        if (part.kind == Simulation2D::Part::Kind::Polygon && part.sensor == body.isSensor()) {
            outlines.emplace_back(part.points.begin(), part.points.begin() + static_cast<std::ptrdiff_t>(part.pointCount));
        }
    }

    if (outlines.empty()) {
        return {};
    }

    Options local = options;
    if (options.impact) {
        local.impact = (*options.impact - position).rotated(-rotation);
    }

    // Every piece moves like the point of the original body where it sits, spinning at the same rate.
    const math::Vec2 velocity = body.getLinearVelocity();
    const float spin = body.getAngularVelocity();
    const math::Vec2 center = body.getWorldCenter();
    const Body2D::Options settings{.type = body.getType(), .material = body.getMaterial(), .filter = body.getFilter(), .sensor = body.isSensor(), .events = body.getEvents(), .position = position, .rotation = rotation, .angularVelocity = spin, .linearDamping = body.getLinearDamping(), .angularDamping = body.getAngularDamping(), .gravityScale = body.getGravityScale(), .locks = body.getMotionLocks(), .bullet = body.isBullet(), .continuousThreshold = body.getContinuousThreshold(), .fastRotation = simulation.hasFastRotation(body.getId()), .sleepEnabled = body.isSleepEnabled(), .sleepVelocity = body.getSleepVelocity()};
    const bool enabled = body.isEnabled();

    // Cells that meet near the impact point leave slivers thinner than the simulation of the world holds, which add nothing to the collision and are left out. A failure halfway, such as a triangulation that fails, leaves the body whole.
    std::vector<Body2D> fragments;
    try {
        for (const std::vector<std::vector<math::Vec2>>& piece : splitPolygon(outlines, local)) {
            std::vector<std::vector<math::Vec2>> parts = math::Polygon2D::decompose(piece, Simulation2D::kMaxPolygonPoints);
            std::erase_if(parts, [&simulation](const std::vector<math::Vec2>& part) { return !simulation.isSolidPolygon(part); });

            if (parts.empty()) {
                continue;
            }

            const math::Vec2 offset = position + math::Geometry2D::centroid(piece.front()).rotated(rotation) - center;
            CollisionShape2D::Compound compound;
            for (std::vector<math::Vec2>& part : parts) {
                compound.children.push_back({.shape = CollisionShape2D::make(CollisionShape2D::Polygon{.points = std::move(part)})});
            }

            Body2D::Options placed = settings;
            placed.shape = CollisionShape2D::make(std::move(compound));
            placed.linearVelocity = velocity + math::Vec2{-spin * offset.y, spin * offset.x};
            fragments.push_back(world.addBody(placed));
            fragments.back().setEnabled(enabled);
        }
    } catch (...) {
        for (Body2D& fragment : fragments) {
            fragment.destroy();
        }

        throw;
    }

    if (!fragments.empty()) {
        body.destroy();
    }

    return fragments;
}

} // namespace haylen::physics2d
