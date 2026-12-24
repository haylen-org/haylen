#pragma once

#include <box2d/box2d.h>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionFilter2D.hpp"
#include "haylen/2d/physics/PhysicsMaterial2D.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d::box2d {

// Converts between world units and engine types and the meters and definitions of Box2D.
class Converter2D final {
  public:
    using Contact = physics2d::Simulation2D::Contact;

    // The linear slop of Box2D in meters, the shortest distance between two points that it tells apart.
    static constexpr float kLinearSlop = 0.005F;

    [[nodiscard]] static b2Vec2 toMeters(math::Vec2 value, float scale) noexcept;
    [[nodiscard]] static math::Vec2 toPixels(b2Vec2 value, float scale) noexcept;
    [[nodiscard]] static math::Rect2D toRect(b2AABB box, float scale) noexcept;

    // Returns the body of a shape, or 0 for a shape that is gone.
    [[nodiscard]] static std::uint64_t toBody(b2ShapeId shape) noexcept;

    // Returns the contact between two shapes with their bodies, or 0 for shapes that are gone, and without points.
    [[nodiscard]] static Contact toContact(b2ShapeId first, b2ShapeId second) noexcept;

    // Reads a manifold that the last step solved from the first shape toward the second into the contact, in world units, with the speed at which the shapes closed in.
    static void readManifold(Contact& contact, const b2Manifold& manifold, b2BodyId first, float scale) noexcept;

    // Returns the contact between two shapes as the last step solved it, which has no points once the contact is gone.
    [[nodiscard]] static Contact toSolvedContact(b2ShapeId first, b2ShapeId second, b2ContactId contact, float scale) noexcept;
    [[nodiscard]] static b2BodyType toBodyType(Body2D::Type type) noexcept;
    // Box2D keeps 64 bits of categories, and the filters of the engine use the lower 32. Every part holds this bit in its mask besides its own mask, so a query that finds parts by their category alone takes it as its category and sees every part, even one whose mask is zero.
    static constexpr std::uint64_t kQueryBit = std::uint64_t{1} << 32U;

    [[nodiscard]] static b2Filter toFilter(const CollisionFilter2D& filter) noexcept;
    [[nodiscard]] static CollisionFilter2D toCollisionFilter(b2Filter filter) noexcept;

    // The query filter of a part that moves through the world like a body with the filter, such as a character, which sees what the filter collides with.
    [[nodiscard]] static b2QueryFilter toQueryFilter(const CollisionFilter2D& filter) noexcept;

    // The query filter that finds the parts whose category shares a bit with the mask.
    [[nodiscard]] static b2QueryFilter toQueryFilter(std::uint32_t mask) noexcept;

    // Converts a material with the tangent speed in meters per second.
    [[nodiscard]] static b2SurfaceMaterial toSurfaceMaterial(const PhysicsMaterial2D& material, float scale) noexcept;
    [[nodiscard]] static b2ShapeDef toShapeDef(const PhysicsMaterial2D& material, const CollisionFilter2D& filter, bool sensor, const Body2D::Events& events, float scale) noexcept;
    // The child of a compound that a part belongs to, which the part keeps as its user data, and nothing for a part of another shape or a part that is gone.
    [[nodiscard]] static void* toUserData(std::optional<std::uint32_t> child) noexcept;
    [[nodiscard]] static std::optional<std::uint32_t> toChild(b2ShapeId part) noexcept;
    // Turns points by the rotation, moves them by the position and converts them to meters.
    [[nodiscard]] static std::vector<b2Vec2> toLocalPoints(std::span<const math::Vec2> points, math::Vec2 position, float rotation, float scale);
};

} // namespace haylen::physics2d::box2d
