#pragma once

#include <box2d/box2d.h>

#include <cstdint>
#include <optional>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"

namespace haylen::physics2d {

// The Box2D parts of a live body, which its shape and the settings that the world keeps for the body make: one part for each circle, box, capsule, segment and convex piece of a polygon, and one for each segment of a chain. Each part keeps the index of its child of a compound.
class BodyParts2D final {
  public:
    BodyParts2D(World2D& owner, std::uint64_t body) noexcept;

    // Returns the parts of a live body.
    [[nodiscard]] static std::vector<b2ShapeId> read(std::uint64_t body);

    // Destroys every part and builds the parts of the shape of the body again, which give the body the mass of their density and area.
    void build();
    void buildChild(const CollisionShape2D::Child& child, std::uint32_t index);

    // Destroys the parts of one child, or every part for nothing.
    void destroy(std::optional<std::uint32_t> child);

    // Moves the parts of the children after a removed one down by one index.
    void renumber(std::uint32_t removed);

    // Applies the material, filter and events of the body to every part that takes no value of its own child.
    void update();

    [[nodiscard]] std::vector<Body2D::Outline> getOutlines() const;

  private:
    // Round outlines take one step for every two world units of radius, within these bounds for a whole turn.
    static constexpr int kMinimumTurnSteps = 16;
    static constexpr int kMaximumTurnSteps = 96;

    void buildPart(const CollisionShape2D& shape, math::Vec2 position, float rotation, const Material2D& material, const CollisionFilter2D& filter, bool sensor, std::optional<std::uint32_t> child);
    void buildPolygon(const CollisionShape2D& shape, math::Vec2 position, float rotation, const b2ShapeDef& def, std::vector<b2ShapeId>& parts);
    void buildChain(const CollisionShape2D::Chain& chain, math::Vec2 position, float rotation, const b2ShapeDef& shape, std::vector<b2ShapeId>& parts);
    [[nodiscard]] Body2D::Outline getPartOutline(b2ShapeId part) const;
    [[nodiscard]] Body2D::Outline getCapsuleOutline(const b2Capsule& capsule, const b2Transform& transform) const;
    [[nodiscard]] Body2D::Outline getChainOutline(b2ChainId chain) const;

    World2D& world;
    std::uint64_t id;
};

} // namespace haylen::physics2d
