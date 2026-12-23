#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "2d/navigation/delaunay/NavGraph2D.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/2d/navigation/NavQueryFilter2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Segment2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::navigation2d::delaunay {

// Pulls the way through a corridor of triangles tight, with the buffers it reuses. The corners of the triangles are not all corners of walls, such as those on the border of two tiles, so the string that the funnel algorithm pulls through the corridor lets go of every corner that holds nothing and rests on the ends of the walls it then meets. An agent with a radius takes the same way around the same walls, along circles of the radius around their ends.
class TautPath2D final {
  public:
    // Adds the points of the way from `from` through the edges of the corridor to `to` to the path.
    void pull(const NavGraph2D& graph, const NavQueryFilter2D& filter, std::span<const std::uint32_t> corridor, math::Vec2 from, math::Vec2 to, float radius, NavMesh2D::Path& path);

    // Adds a point that is not the last one of the path already.
    static void addPoint(NavMesh2D::Path& path, math::Vec2 point);

  private:
    // The ends of an edge of the corridor.
    struct Portal {
        math::Vec2 right;
        math::Vec2 left;
    };

    // A corner of the string, which is on the left of the way with `side` 1, on its right with `side` -1 and an end of the way with 0.
    struct Corner {
        math::Vec2 point;
        float side = 0.0F;
    };

    // A corner the path turns around at a radius, with its place along the string, which counts its corners.
    struct Turn {
        math::Vec2 corner;
        float side = 0.0F;
        float radius = 0.0F;
        float place = 0.0F;

        // The path never lets go of the turn.
        bool kept = false;
    };

    // The straight part of the path between two turns, with the places of both along the string.
    struct Leg {
        math::Vec2 start;
        math::Vec2 end;
        math::Vec2 direction;
        float startPlace = 0.0F;
        float endPlace = 0.0F;
    };

    // A side that the way stays on the left of in a y-up frame, a wall or the border of an area that costs more or that the filter excludes.
    struct Barrier {
        math::Segment2D side;
        bool wall = false;
    };

    // The side of the string that a point near it lies on, and the place of the closest point of the string.
    struct Placement {
        float side = 0.0F;
        float place = 0.0F;
    };

    // The least share of its length that a shorter way saves.
    static constexpr double kShorterShare = 1e-12;

    // A turn takes at most this many corners, which stay within two hundredths of the radius of its circle.
    static constexpr int kMaxBendCorners = 8;

    // A turn whose sine is below this goes straight on.
    static constexpr float kStraight = 1e-5F;

    // Returns twice the signed area of the triangle `a, b, c` in the orientation the funnel algorithm uses.
    [[nodiscard]] static float area(math::Vec2 a, math::Vec2 b, math::Vec2 c) noexcept;

    // Returns the direction of the line from the point that passes the target at the signed offset, positive on its left, turning a right angle when the target is closer than the offset.
    [[nodiscard]] static math::Vec2 tangentDirection(math::Vec2 from, math::Vec2 to, float offset);

    // Returns the side of the line along the direction that a barrier which ends on it blocks.
    [[nodiscard]] static float findBlockedSide(const Barrier& barrier, math::Vec2 end, math::Vec2 direction) noexcept;
    [[nodiscard]] static bool isSame(math::Vec2 lhs, math::Vec2 rhs) noexcept;

    void collectBarriers(const NavGraph2D& graph, const NavQueryFilter2D& filter, const math::Rect2D& reach);

    // Pulls the string through the portals with the funnel algorithm.
    void runFunnel();

    // Lets the string go of the corners that hold nothing until it rests only on ends of barriers.
    void tighten(const NavGraph2D& graph, const NavQueryFilter2D& filter);

    // Fills `wrapped` with the corners the string rests on between two corners once it lets go of the one between them.
    void wrap(math::Vec2 previous, math::Vec2 corner, math::Vec2 next, float side);

    // Whether the way over `wrapped` is shorter than the one over the corner.
    [[nodiscard]] bool isShorter(math::Vec2 previous, math::Vec2 corner, math::Vec2 next) const noexcept;
    [[nodiscard]] bool holdsString(math::Vec2 end, const Barrier& barrier, math::Vec2 previous, math::Vec2 corner, math::Vec2 next, float side) const noexcept;

    // Turns the corners of the string into turns at the radius, and adds the ends of walls that the path then comes too close to.
    void widen(const NavGraph2D& graph, const NavQueryFilter2D& filter, float radius);
    [[nodiscard]] float getRoom(math::Vec2 corner, float radius) const noexcept;

    // The leg into the turn at `last` from the one before the turn at `first`, which passes by the turns between them.
    [[nodiscard]] Leg getLeg(std::size_t first, std::size_t last) const;

    // How much farther than its room the leg passes a corner on that side, negative for one it comes too close to.
    [[nodiscard]] static float getGap(const Leg& leg, math::Vec2 corner, float side, float room) noexcept;

    // Whether the path keeps the room of the turn without turning there.
    [[nodiscard]] bool isIdle(std::size_t index) const;
    [[nodiscard]] Placement placeOnString(math::Vec2 point, const Barrier& barrier, const Leg& leg) const noexcept;
    [[nodiscard]] std::optional<Turn> findTurn(const NavGraph2D& graph, const NavQueryFilter2D& filter, const Leg& leg, float radius);

    // Adds the points of the path along its turns.
    void bend(const NavGraph2D& graph, const NavQueryFilter2D& filter, NavMesh2D::Path& path);

    // Fills `corners` with the corners of a polygon of that many corners around a turn, whose sides touch the circle.
    void collectCorners(const Turn& turn, math::Vec2 in, float angle, int count);
    [[nodiscard]] bool hasRoom(const NavGraph2D& graph, const NavQueryFilter2D& filter, math::Vec2 point, float radius);

    std::vector<Portal> portals;
    std::vector<Corner> string;
    std::vector<Turn> turns;
    std::vector<math::Vec2> released;
    std::vector<Barrier> barriers;
    std::vector<math::Vec2> held;
    std::vector<Corner> wrapped;
    std::vector<math::Vec2> corners;
    std::vector<std::uint32_t> found;
};

} // namespace haylen::navigation2d::delaunay
