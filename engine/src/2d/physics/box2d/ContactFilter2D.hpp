#pragma once

#include <box2d/box2d.h>

#include <cstdint>
#include <utility>
#include <vector>

#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d::box2d {

class Simulation2D;

// Decides in the pre-solve callback of Box2D whether a contact holds, first against the one-way platforms and then against the contact handler of the simulation, which also changes the friction and restitution of the contact, and in its pre-continuous callback whether a fast body stops on what it hits. The callbacks may run on several threads at once, so they only read the platforms, the dropping bodies, the standing contacts and the handler, which change between steps, and the bodies, which stay still while Box2D collides.
class ContactFilter2D final {
  public:
    // The context of both callbacks is the simulation.
    static void preSolve(b2ShapeId shapeA, b2ShapeId shapeB, b2Manifold* manifold, b2ContactMaterial* material, void* context);
    static bool preContinuous(b2ShapeId shapeA, b2ShapeId shapeB, b2Pos point, b2Vec2 normal, void* context);

    // Lists the shapes that touch a one-way platform after a step, which only those the platform held do, sorted for the lookups of the next step.
    void collectStanding(const Simulation2D& simulation);

  private:
    // The deepest point of a contact in world space and how far the shapes overlap there, negative while they do.
    struct Touch {
        b2Vec2 point{};
        float separation = 0.0F;
    };

    [[nodiscard]] static bool validate(const Simulation2D& simulation, b2ShapeId shapeA, b2ShapeId shapeB);
    [[nodiscard]] static bool listen(const Simulation2D& simulation, b2ShapeId shapeA, b2ShapeId shapeB, const b2Manifold& manifold, b2ContactMaterial& material);
    [[nodiscard]] static Touch deepest(b2ShapeId shapeA, const b2Manifold& manifold);
    [[nodiscard]] static bool holds(const Simulation2D& simulation, b2ShapeId platform, b2ShapeId other, math::Vec2 normal, const Touch& touch);

    std::vector<std::pair<std::uint64_t, std::uint64_t>> standing;
    std::vector<std::uint64_t> bodies;
    std::vector<b2ContactData> contacts;
};

} // namespace haylen::physics2d::box2d
