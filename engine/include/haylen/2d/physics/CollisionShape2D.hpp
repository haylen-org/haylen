#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

#include "haylen/2d/physics/CollisionFilter2D.hpp"
#include "haylen/2d/physics/PhysicsMaterial2D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The collision shape of 2D bodies, in world units. A shape never changes once it is made, so many bodies of any world share one, and it lives while a body or a compound holds it. A body takes the material, the filter and the sensor flag of its own, and each child of a compound may take its own instead.
class CollisionShape2D final {
  public:
    enum class Kind : std::uint8_t {
        Circle,
        Box,
        Capsule,
        Segment,
        Polygon,
        Chain,
        Compound,
    };

    struct Circle {
        float radius = 0.5F;
    };
    struct Box {
        math::Vec2 size{1.0F, 1.0F};
    };

    // A capsule runs between the centers of its two round ends.
    struct Capsule {
        math::Vec2 first{0.0F, -0.5F};
        math::Vec2 second{0.0F, 0.5F};
        float radius = 0.5F;
    };
    struct Segment {
        math::Vec2 first{-0.5F, 0.0F};
        math::Vec2 second{0.5F, 0.0F};
    };

    // Any simple polygon, which the shape splits into convex pieces of at most eight points.
    struct Polygon {
        std::vector<math::Vec2> points{};
    };

    // A one-sided chain of segments, which suits terrain outlines because bodies slide over its joints without catching. Each segment collides on its left as seen on screen when walking from one point to the next, so a loop listed counter-clockwise on screen holds bodies inside it. A loop closes the outline and needs at least four points, and an open chain needs at least two and collides along every segment between them. The ghosts are the points that a longer outline goes on with before the first point and after the last one of an open chain, so bodies slide over the joints of the chains that share an outline, while an open chain without them goes on straight. A chain never is a sensor.
    struct Chain {
        struct Ghosts {
            math::Vec2 before{};
            math::Vec2 after{};

            [[nodiscard]] friend bool operator==(const Ghosts&, const Ghosts&) noexcept = default;
        };

        std::vector<math::Vec2> points{};
        bool loop = false;
        std::optional<Ghosts> ghosts{};
    };

    // A part of a compound, placed in the space of the compound, which takes the material, filter and sensor flag of the body for each one it leaves unset.
    struct Child {
        std::shared_ptr<const CollisionShape2D> shape{};
        math::Vec2 position{};
        float rotation = 0.0F;
        std::optional<PhysicsMaterial2D> material{};
        std::optional<CollisionFilter2D> filter{};
        std::optional<bool> sensor{};
    };
    struct Compound {
        std::vector<Child> children{};
    };

    using Geometry = std::variant<Circle, Box, Capsule, Segment, Polygon, Chain, Compound>;

    // Throws `std::invalid_argument` with a sentence that says what the shape takes, for a size or a radius that is not positive, a value that is not finite, a polygon whose outline has no area, a chain with too few points, and a compound with a child that is missing, is itself a compound or has a material that `PhysicsMaterial2D::validate` refuses.
    explicit CollisionShape2D(Geometry value);

    // Makes a shape that bodies share.
    [[nodiscard]] static std::shared_ptr<const CollisionShape2D> make(Geometry value);

    [[nodiscard]] Kind getKind() const noexcept {
        return static_cast<Kind>(geometry.index());
    }
    [[nodiscard]] const Geometry& getGeometry() const noexcept {
        return geometry;
    }

    // The convex pieces of a polygon in the space of the shape, at most eight points each, and nothing for the other kinds.
    [[nodiscard]] const std::vector<std::vector<math::Vec2>>& getPieces() const noexcept {
        return pieces;
    }

  private:
    // A convex piece of a polygon holds at most this many points, as many as `Simulation2D::kMaxPolygonPoints`, so every backend builds a piece as one part.
    static constexpr std::size_t kMaxPieceVertices = 8;

    static void requirePositive(const char* message, float value);
    static void requireFinite(const char* message, math::Vec2 value);
    void split(const Polygon& polygon);
    static void checkChain(const Chain& chain);
    static void checkChild(const Child& child);

    Geometry geometry;
    std::vector<std::vector<math::Vec2>> pieces;
};

} // namespace haylen::physics2d

namespace haylen::core {

template <> struct EnumNames<haylen::physics2d::CollisionShape2D::Kind> : EnumTable<haylen::physics2d::CollisionShape2D::Kind> {
    static constexpr std::array<Entry, 7> kNames{{{"circle", Value::Circle}, {"box", Value::Box}, {"capsule", Value::Capsule}, {"segment", Value::Segment}, {"polygon", Value::Polygon}, {"chain", Value::Chain}, {"compound", Value::Compound}}};
};

} // namespace haylen::core
