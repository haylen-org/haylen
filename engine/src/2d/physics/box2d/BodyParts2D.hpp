#pragma once

#include <box2d/box2d.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <variant>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"

namespace haylen::physics2d::box2d {

class Simulation2D;

// The Box2D parts of a live body, which its shape and the settings that the simulation keeps for the body make: one part for each circle, box, capsule, segment and convex piece of a polygon, and one for each segment of a chain. Each part keeps the index of its child of a compound.
class BodyParts2D final {
  public:
    BodyParts2D(Simulation2D& owner, std::uint64_t body) noexcept;

    // Returns the parts of a live body.
    [[nodiscard]] static std::vector<b2ShapeId> read(std::uint64_t body);

    // Returns a part in the space of its body or in the world, in world units.
    [[nodiscard]] static physics2d::Simulation2D::Part readPart(b2ShapeId part, physics2d::Simulation2D::Space space, float scale);

    // Replaces every part by the parts of the shape of the body, which give the body the mass of their density and area. A shape that does not build throws `std::invalid_argument` and leaves the parts and the mass as they were.
    void build();
    void buildChild(const CollisionShape2D::Child& child, std::uint32_t index);

    // Destroys the parts of the child at the index and of every one after it.
    void destroyFrom(std::uint32_t child);

    // Gives the one part of the body the geometry of another shape and returns whether it could, which needs a body of one part and a shape that is a circle, a box, a capsule or one convex polygon. The part stays the same one with its contacts, and a part that has the geometry already stays untouched.
    [[nodiscard]] bool reshape(const CollisionShape2D& shape);

    // Destroys the parts of the children at the indices, in ascending order, and moves the parts of the others down to the indices that they take without them.
    void remove(std::span<const std::uint32_t> children);

    // Applies the material, filter and events of the body to every part that takes no value of its own child.
    void update();

    [[nodiscard]] static std::vector<Body2D::Outline> getOutlines(std::uint64_t body, float scale);

  private:
    // The geometry of a shape that one part of Box2D holds.
    using Geometry = std::variant<b2Circle, b2Capsule, b2Polygon>;

    // Round outlines take one step for every two world units of radius, within these bounds for a whole turn.
    static constexpr int kMinimumTurnSteps = 16;
    static constexpr int kMaximumTurnSteps = 96;

    // Returns the geometry of a circle, a box, a capsule or a polygon of one convex piece placed in the space of the body, or nothing for any other shape. A capsule whose ends meet is a circle, since Box2D has no such capsule.
    [[nodiscard]] static std::optional<Geometry> makeGeometry(const CollisionShape2D& shape, math::Vec2 position, float rotation, float scale);
    [[nodiscard]] static std::optional<b2Polygon> makePolygon(std::span<const math::Vec2> piece, math::Vec2 position, float rotation, float scale);
    [[nodiscard]] static b2ShapeId create(b2BodyId body, const b2ShapeDef& def, const Geometry& geometry);
    [[nodiscard]] static bool holds(b2ShapeId part, const Geometry& geometry);

    // Returns the part of a body of one part that no child of a compound made.
    [[nodiscard]] std::optional<b2ShapeId> findOnlyPart() const;
    void buildParts();
    void destroyParts(std::span<const b2ShapeId> parts);
    void buildPart(const CollisionShape2D& shape, math::Vec2 position, float rotation, const PhysicsMaterial2D& material, const CollisionFilter2D& filter, bool sensor, std::optional<std::uint32_t> child);
    void applyOneWay(b2ShapeId part, const PhysicsMaterial2D& material, float rotation);
    void buildPolygon(const CollisionShape2D& shape, math::Vec2 position, float rotation, const b2ShapeDef& def, std::vector<b2ShapeId>& parts);
    void buildChain(const CollisionShape2D::Chain& chain, math::Vec2 position, float rotation, const b2ShapeDef& shape, std::vector<b2ShapeId>& parts);
    [[nodiscard]] static Body2D::Outline getPartOutline(b2ShapeId part, const b2Transform& transform, float scale);
    [[nodiscard]] static Body2D::Outline getCapsuleOutline(const b2Capsule& capsule, const b2Transform& transform, float scale);
    [[nodiscard]] static Body2D::Outline getChainOutline(b2ChainId chain, const b2Transform& transform, float scale);

    Simulation2D& simulation;
    std::uint64_t id;
};

} // namespace haylen::physics2d::box2d
