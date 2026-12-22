#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "2d/navigation/delaunay/NavGraph2D.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/2d/navigation/NavQueryFilter2D.hpp"
#include "haylen/2d/navigation/NavRayHit2D.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Segment2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::navigation2d::delaunay {

// The queries of a navigation mesh of 2D over its graph, with the buffers they reuse, which grow to the largest query and then stay. Paths run through the corridors of triangles with A* by the cost of their areas, keep the radius of the agent from every wall by passing each edge only through its part that is clear of the walls near it, and are pulled straight with the funnel algorithm, turning around circles of the radius at the corners of the walls.
class NavMeshQuery2D final {
  public:
    // Fills the path and returns how many triangles the search visited.
    std::size_t findPath(const NavGraph2D& graph, math::Vec2 start, math::Vec2 goal, const NavMesh2D::QueryOptions& options, NavMesh2D::Path& path);

    [[nodiscard]] std::optional<NavMesh2D::Location> findNearest(const NavGraph2D& graph, math::Vec2 point, const NavMesh2D::QueryOptions& options);
    [[nodiscard]] std::optional<NavRayHit2D> raycast(const NavGraph2D& graph, math::Vec2 start, math::Vec2 end, const NavMesh2D::QueryOptions& options);
    [[nodiscard]] std::optional<NavMesh2D::Location> moveAlongSurface(const NavGraph2D& graph, math::Vec2 start, math::Vec2 end, const NavMesh2D::QueryOptions& options);
    [[nodiscard]] std::optional<NavMesh2D::WallHit> findDistanceToWall(const NavGraph2D& graph, math::Vec2 point, float radius, const NavMesh2D::QueryOptions& options);
    [[nodiscard]] std::optional<NavMesh2D::Location> findRandomPoint(const NavGraph2D& graph, math::Random& random, const NavMesh2D::QueryOptions& options) const;
    [[nodiscard]] std::optional<NavMesh2D::Location> findRandomPointAround(const NavGraph2D& graph, math::Vec2 center, float radius, math::Random& random, const NavMesh2D::QueryOptions& options);

  private:
    struct OpenNode {
        float estimate = 0.0F;
        std::uint32_t node = 0;
    };

    // The part of an edge that an agent of the radius passes, with the corner of the wall that bounds each end and the radius to turn around it, which is 0 for an end that no wall bounds.
    struct Clearance {
        bool open = false;
        math::Vec2 right;
        math::Vec2 left;
        math::Vec2 rightCorner;
        math::Vec2 leftCorner;
        float rightRadius = 0.0F;
        float leftRadius = 0.0F;
    };

    // The part of an edge that one wall blocks, from `low` to `high` along it.
    struct Block {
        float low = 0.0F;
        float high = 0.0F;
        std::uint32_t wall = 0;
    };

    // A corner the path turns around, on its left with `side` 1 and on its right with `side` -1.
    struct Turn {
        math::Vec2 corner;
        float side = 0.0F;
        float radius = 0.0F;
    };

    // The end of the search: the triangle it reached or the one closest to the goal, whether it reached the goal and how many triangles it visited.
    struct Search {
        std::uint32_t last = 0;
        bool reached = false;
        std::size_t visited = 0;
    };

    static constexpr std::uint8_t kNoSide = 3;

    // Where a walk along a segment through the triangles stopped: the triangle it ended in, the point it reached, and the side of the triangle that stopped it, which is `kNoSide` for a walk that reached the end of its segment.
    struct Walk {
        std::uint32_t node = 0;
        math::Vec2 point;
        std::uint8_t wall = kNoSide;
    };

    static constexpr std::uint32_t kNoEdge = 0xFFFFFFFFU;

    // A move slides along at most this many walls, such as a wall and then the other wall of a corner.
    static constexpr std::size_t kMaxSlides = 3;

    // A slide runs this far inside the wall it follows, so its walk does not stop on that wall again at once.
    static constexpr float kSlideInset = NavGraph2D::kEdgeTolerance * 0.5F;
    static constexpr std::size_t kRandomTries = 16;
    static const NavQueryFilter2D kDefaultFilter;

    [[nodiscard]] static const NavQueryFilter2D& getFilter(const NavMesh2D::QueryOptions& options) noexcept;
    [[nodiscard]] static bool isWorse(const OpenNode& lhs, const OpenNode& rhs) noexcept;

    // Returns twice the signed area of the triangle `a, b, c` in the orientation the funnel algorithm uses.
    [[nodiscard]] static float area(math::Vec2 a, math::Vec2 b, math::Vec2 c) noexcept;

    // Returns the direction of the line from the point that passes the target at the signed offset, positive on its left, turning a right angle when the target is closer than the offset.
    [[nodiscard]] static math::Vec2 tangentDirection(math::Vec2 from, math::Vec2 to, float offset);

    // Returns the part of the segment from `start` along `direction` that lies closer than the radius to the wall, in shares of the direction, or nothing.
    [[nodiscard]] static std::optional<std::pair<float, float>> findBlock(math::Vec2 start, math::Vec2 direction, const math::Segment2D& wall, float radius) noexcept;

    // These add the points where a segment or a second circle crosses the circle of the radius around the center.
    static void addCrossings(const math::Segment2D& piece, math::Vec2 center, float radius, std::vector<math::Vec2>& crossings);
    static void addCrossings(math::Vec2 center, math::Vec2 other, float radius, std::vector<math::Vec2>& crossings);

    [[nodiscard]] NavMesh2D::Location locate(const NavGraph2D& graph, std::uint32_t node, math::Vec2 point) const;

    // Stamps a new search, so no buffer needs clearing, and grows the buffers to the graph.
    void beginSearch(const NavGraph2D& graph);

    [[nodiscard]] Clearance getClearance(const NavGraph2D& graph, std::uint32_t edge, float radius);

    // Returns the point itself when it is the radius away from every wall, otherwise the closest point within twice the radius that is, when the point can step straight to it.
    [[nodiscard]] std::optional<NavGraph2D::Nearest> findRoom(const NavGraph2D& graph, const NavGraph2D::Nearest& point, float radius, const NavQueryFilter2D& filter);
    [[nodiscard]] bool hasRoom(math::Vec2 spot, float radius) const noexcept;
    [[nodiscard]] bool canStep(math::Vec2 from, math::Vec2 to) const noexcept;

    [[nodiscard]] Search search(const NavGraph2D& graph, const NavGraph2D::Nearest& from, const NavGraph2D::Nearest& to, const NavMesh2D::QueryOptions& options);

    // Pulls the path straight from `from` through the edges of the corridor from `begin` to `end` to `to`, and adds its points to the path.
    void pullString(const NavGraph2D& graph, math::Vec2 from, math::Vec2 to, std::size_t begin, std::size_t end, float radius, NavMesh2D::Path& path);
    void bendAroundTurns(math::Vec2 start, math::Vec2 goal, NavMesh2D::Path& path);
    static void addPoint(NavMesh2D::Path& path, math::Vec2 point);

    [[nodiscard]] static Walk walk(const NavGraph2D& graph, std::uint32_t node, math::Vec2 origin, math::Vec2 end, const NavQueryFilter2D& filter);

    // Visits the triangles that the filter passes and that reach the circle from the start triangle without crossing a wall or a link, at most `maxNodes` of them, into `queue`.
    void flood(const NavGraph2D& graph, std::uint32_t start, math::Vec2 center, float radius, const NavQueryFilter2D& filter, std::size_t maxNodes);

    std::vector<std::uint32_t> visits;
    std::uint32_t visit = 0;
    std::vector<float> scores;
    std::vector<std::uint32_t> parentEdges;
    std::vector<std::uint32_t> parents;
    std::vector<math::Vec2> entries;
    std::vector<OpenNode> open;
    std::vector<std::uint32_t> clearanceVisits;
    std::vector<Clearance> clearances;
    std::vector<Block> blocks;
    std::vector<std::uint32_t> found;
    std::vector<math::Segment2D> nearWalls;
    std::vector<math::Segment2D> offsets;
    std::vector<math::Vec2> spots;
    std::vector<std::uint32_t> corridor;
    std::vector<std::uint32_t> queue;
    std::vector<float> weights;

    // The funnel of one stretch of the path: the ends of its edges, the corners and radii they turn around, and the turns it makes.
    std::vector<Clearance> portals;
    std::vector<Turn> turns;
    std::vector<math::Vec2> directions;
};

} // namespace haylen::navigation2d::delaunay
