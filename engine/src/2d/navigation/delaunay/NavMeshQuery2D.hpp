#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "2d/navigation/delaunay/CellLocator2D.hpp"
#include "2d/navigation/delaunay/ClearCell2D.hpp"
#include "2d/navigation/delaunay/NavGraph2D.hpp"
#include "2d/navigation/delaunay/TautPath2D.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/2d/navigation/NavQueryFilter2D.hpp"
#include "haylen/2d/navigation/NavRayHit2D.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Segment2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::navigation2d::delaunay {

// The queries of a navigation mesh of 2D over its graph, with the buffers they reuse, which grow to the largest query and then stay. Paths run through the corridors of triangles with A* by the cost of their areas. An agent with a radius passes each triangle only between the openings that the walls near it leave together, so it fits everywhere the search goes, and the way it finds is then pulled tight around the ends of the walls.
class NavMeshQuery2D final {
  public:
    // Fills the path and returns how many triangles the search visited.
    std::size_t findPath(const NavGraph2D& graph, math::Vec2 start, math::Vec2 goal, const NavMesh2D::QueryOptions& options, NavMesh2D::Path& path);

    [[nodiscard]] std::optional<NavMesh2D::Location> findNearest(const NavGraph2D& graph, math::Vec2 point, const NavMesh2D::QueryOptions& options);
    [[nodiscard]] std::optional<NavRayHit2D> raycast(const NavGraph2D& graph, math::Vec2 start, math::Vec2 end, const NavMesh2D::QueryOptions& options);

    // Whether the straight way between the points stays on the mesh and keeps the radius of the options away from every wall, or as far as the start is from a wall that the start is closer to.
    [[nodiscard]] bool isWayClear(const NavGraph2D& graph, math::Vec2 start, math::Vec2 end, const NavMesh2D::QueryOptions& options);
    [[nodiscard]] std::optional<NavMesh2D::Location> moveAlongSurface(const NavGraph2D& graph, math::Vec2 start, math::Vec2 end, const NavMesh2D::QueryOptions& options);
    [[nodiscard]] std::optional<NavMesh2D::WallHit> findDistanceToWall(const NavGraph2D& graph, math::Vec2 point, float radius, const NavMesh2D::QueryOptions& options);
    [[nodiscard]] std::optional<NavMesh2D::Location> findRandomPoint(const NavGraph2D& graph, math::Random& random, const NavMesh2D::QueryOptions& options) const;
    [[nodiscard]] std::optional<NavMesh2D::Location> findRandomPointAround(const NavGraph2D& graph, math::Vec2 center, float radius, math::Random& random, const NavMesh2D::QueryOptions& options);

  private:
    struct OpenState {
        float estimate = 0.0F;
        std::uint32_t state = 0;
    };

    // One region of a triangle in a search, or one place without an opening whose region is `kNoRegion`: the cost to reach it, the point the search enters it by and the state and the edge it comes from.
    struct State {
        std::uint32_t node = 0;
        std::uint32_t region = 0;
        float score = 0.0F;
        math::Vec2 entry;
        std::uint32_t parent = 0;
        std::uint32_t edge = 0;
        bool settled = false;
    };

    // The part of an edge that an agent of the radius passes, with the state of the region of its triangle that it leaves from.
    struct Gate {
        std::uint32_t edge = 0;
        std::uint32_t state = 0;
        math::Vec2 right;
        math::Vec2 left;
    };

    // What a search holds of a triangle it opened: its states, one for each region, and its gates.
    struct Cell {
        std::uint32_t firstState = 0;
        std::uint32_t firstGate = 0;
        std::uint32_t gateCount = 0;
    };

    // The end of the search: the state it reached or the one closest to the goal, the point the path ends at, whether it reached the goal and how many states it visited.
    struct Search {
        std::uint32_t last = 0;
        math::Vec2 end;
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
    static constexpr std::uint32_t kNoState = 0xFFFFFFFFU;

    // A move slides along at most this many walls, such as a wall and then the other wall of a corner.
    static constexpr std::size_t kMaxSlides = 3;

    // A slide runs this far inside the wall it follows, so its walk does not stop on that wall again at once.
    static constexpr float kSlideInset = NavGraph2D::kEdgeTolerance * 0.5F;
    static constexpr std::size_t kRandomTries = 16;

    // The walls near a way are collected for one of these parts of it after another, so a way that a wall near its start blocks never reads the walls near its end.
    static constexpr std::size_t kWayParts = 8;
    static const NavQueryFilter2D kDefaultFilter;

    [[nodiscard]] static const NavQueryFilter2D& getFilter(const NavMesh2D::QueryOptions& options) noexcept;
    [[nodiscard]] static bool isWorse(const OpenState& lhs, const OpenState& rhs) noexcept;

    // These add the points where a segment or a second circle crosses the circle of the radius around the center.
    static void addCrossings(const math::Segment2D& piece, math::Vec2 center, float radius, std::vector<math::Vec2>& crossings);
    static void addCrossings(math::Vec2 center, math::Vec2 other, float radius, std::vector<math::Vec2>& crossings);

    [[nodiscard]] NavMesh2D::Location locate(const NavGraph2D& graph, std::uint32_t node, math::Vec2 point) const;

    // Stamps a new search, so no buffer needs clearing, and grows the buffers to the graph.
    void beginSearch(const NavGraph2D& graph);

    // Fills `nearWalls` with the walls that reach the area.
    void collectNearWalls(const NavGraph2D& graph, const math::Rect2D& reach);

    // Returns the point itself when it is the radius away from every wall, otherwise the closest point within twice the radius that is, when the point can step straight to it.
    [[nodiscard]] std::optional<NavGraph2D::Nearest> findRoom(const NavGraph2D& graph, const NavGraph2D::Nearest& point, float radius, const NavQueryFilter2D& filter);
    [[nodiscard]] bool hasRoom(math::Vec2 spot, float radius) const noexcept;

    // Whether a part of a way from the start keeps the radius away from the walls in `nearWalls`, as `isWayClear` does.
    [[nodiscard]] bool hasRoom(const math::Segment2D& part, math::Vec2 start, float radius) const noexcept;
    [[nodiscard]] bool canStep(math::Vec2 from, math::Vec2 to) const noexcept;

    // Fills `spots` with the places where the spot with room closest to the point may lie.
    void collectSpots(math::Vec2 point, float radius);

    // Makes `cell` the clear parts of the triangle for the radius, with the walls near it in `nearWalls`.
    void buildCell(const NavGraph2D& graph, std::uint32_t node, float radius);

    // Returns the state of a point in the triangle that `cell` holds, and adds one for a place without an opening that the search meets for the first time.
    [[nodiscard]] std::uint32_t placeState(std::uint32_t node, math::Vec2 point);

    // Adds the states and the gates of a triangle that the search meets for the first time.
    void openCell(const NavGraph2D& graph, std::uint32_t node, float radius);
    [[nodiscard]] std::uint32_t findState(const NavGraph2D& graph, std::uint32_t node, math::Vec2 point, float radius);

    // Returns the state that the gate leads to on the other side of its edge, or `kNoState`.
    [[nodiscard]] std::uint32_t crossGate(const NavGraph2D& graph, const Gate& gate, std::uint32_t from, float radius);
    [[nodiscard]] Search search(const NavGraph2D& graph, const NavGraph2D::Nearest& from, const NavGraph2D::Nearest& to, const NavMesh2D::QueryOptions& options);
    void expand(const NavGraph2D& graph, std::uint32_t current, math::Vec2 goal, const NavMesh2D::QueryOptions& options);
    void reach(std::uint32_t state, std::uint32_t parent, std::uint32_t edge, math::Vec2 entry, float score, math::Vec2 goal);

    // Returns the point of the state closest to the goal that has room.
    [[nodiscard]] math::Vec2 findEnd(const NavGraph2D& graph, std::uint32_t state, math::Vec2 goal, float radius);

    // Ends the search at the settled state whose closest point to the goal is the closest of all.
    void endNearGoal(const NavGraph2D& graph, math::Vec2 goal, float radius, Search& result);

    [[nodiscard]] static Walk walk(const NavGraph2D& graph, std::uint32_t node, math::Vec2 origin, math::Vec2 end, const NavQueryFilter2D& filter);

    // Visits the triangles that the filter passes and that reach the circle from the start triangle without crossing a wall or a link, at most `maxNodes` of them, into `queue`.
    void flood(const NavGraph2D& graph, std::uint32_t start, math::Vec2 center, float radius, const NavQueryFilter2D& filter, std::size_t maxNodes);

    std::vector<std::uint32_t> visits;
    std::uint32_t visit = 0;
    std::vector<Cell> cells;
    std::vector<State> states;
    std::vector<std::uint32_t> pockets;
    std::vector<Gate> gates;
    std::vector<OpenState> open;
    std::vector<OpenState> ends;
    ClearCell2D cell;
    CellLocator2D locator;
    TautPath2D taut;
    std::vector<std::uint32_t> found;
    std::vector<math::Segment2D> nearWalls;
    std::vector<math::Segment2D> offsets;
    std::vector<math::Vec2> spots;
    std::vector<std::uint32_t> corridor;
    std::vector<std::uint32_t> queue;
    std::vector<float> weights;
};

} // namespace haylen::navigation2d::delaunay
