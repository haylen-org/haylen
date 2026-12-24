#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/navigation/NavLink2D.hpp"
#include "haylen/2d/navigation/NavMeshSettings2D.hpp"
#include "haylen/2d/navigation/NavObstacle2D.hpp"
#include "haylen/2d/navigation/NavQueryFilter2D.hpp"
#include "haylen/2d/navigation/NavRayHit2D.hpp"
#include "haylen/2d/navigation/NavigationCapabilities2D.hpp"
#include "haylen/2d/navigation/SourceGeometry2D.hpp"
#include "haylen/assets/SharedAsset.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::debug {
class DebugDrawClient;
}

namespace haylen::navigation2d {

class Backend2D;
class NavMeshBackend2D;

// A navigation mesh of 2D: the walkable area of a world as triangles in tiles, built from a `SourceGeometry2D` by a `Backend2D`, which `delaunay` does with a constrained Delaunay triangulation, with the areas that query filters give a cost, the off-mesh links that cross its gaps and the obstacles that carve it while they stand. Queries find paths for agents of any radius, the nearest point, rays along the area and random points, in the units of the world, on the frame thread. Builds and the rebuilds of tiles run on the task pool, and their tiles take their place on the frame thread in `update`, so a query never waits for a build and never sees half of one. The mesh checks every value and hands it to the part that its backend made for it. A mesh moves but does not copy.
class NavMesh2D final : public assets::SharedAsset<NavMesh2D> {
  public:
    // A triangle of the mesh. A reference stays valid until its tile rebuilds.
    using PolygonRef = std::uint64_t;

    // Where a query searches and what it may cross. Points within `searchExtents` of the mesh, half the size of a box around them, snap to it. A path search visits at most `maxNodes` triangles and keeps at most `maxPolygons` of them and `maxPoints` points, and a search that runs out of any of them answers with the partial path it found. A path keeps `radius` away from every wall, so an agent of that radius fits through each gap it takes.
    struct QueryOptions {
        const NavQueryFilter2D* filter = nullptr;
        math::Vec2 searchExtents{32.0F, 32.0F};
        std::size_t maxNodes = 4096;
        std::size_t maxPolygons = 1024;
        std::size_t maxPoints = 256;
        float radius = 0.0F;
    };

    // A point on the mesh, its triangle and the area of that triangle.
    struct Location {
        math::Vec2 position;
        PolygonRef polygon = 0;
        std::uint8_t area = 0;
    };

    // The path from the start to the goal, which turns around the corners of the walls the radius away from them. The item of `links` at a point is the link that starts there, or 0. A `Partial` path ends at the point of the mesh closest to the goal that the start reaches, because the goal is cut off or the search ran out, and an `Outside` path has no points, because the start or the goal is not within the search extents of the mesh or has no room for the radius.
    struct Path {
        enum class Status : std::uint8_t {
            Complete,
            Partial,
            Outside,
        };

        std::vector<math::Vec2> points;
        std::vector<std::uint32_t> links;
        Status status = Status::Complete;
        float length = 0.0F;
    };

    // The closest wall within the radius of a point, with its distance, the closest point on it and the direction from it toward the point.
    struct WallHit {
        float distance = 0.0F;
        math::Vec2 position;
        math::Vec2 normal;
    };

    // The triangles of the mesh, three corners each with its area, such as to draw the mesh.
    struct Triangles {
        std::vector<math::Vec2> corners;
        std::vector<std::uint8_t> areas;
    };

    using BuildCallback = std::function<void(core::Result<NavMesh2D>)>;

    // Describes the type for the type registry, whose objects plugins and scripts hand to each other.
    static void describe(core::TypeBuilder<NavMesh2D>& type);

    // Takes the part that a backend made, such as a mesh that a backend of a plugin built itself. Throws `std::invalid_argument` for an empty part.
    explicit NavMesh2D(std::unique_ptr<NavMeshBackend2D> value);
    NavMesh2D(NavMesh2D&& other) noexcept;
    NavMesh2D& operator=(NavMesh2D&& other) noexcept;
    ~NavMesh2D();

    // Builds the geometry with the settings and the backend on the calling thread. Throws `std::invalid_argument` for settings out of their range, geometry without polygons or more tiles than a mesh holds.
    [[nodiscard]] static NavMesh2D build(const Backend2D& backend, const SourceGeometry2D& source, const NavMeshSettings2D& settings);

    // Builds on the task pool with the backend, which `delaunay` spreads over a job for each tile, and calls back on the frame thread with the mesh or the error. The end of the owner cancels the build and drops the call. Settings out of their range and geometry without polygons throw at once.
    static void buildAsync(core::JobSystem& jobs, const Backend2D& backend, std::shared_ptr<const SourceGeometry2D> source, const NavMeshSettings2D& settings, BuildCallback callback, core::Lifetime owner = {});

    // Writes the mesh as the bytes of a `.navmesh2d` file of its backend, which `decode` with the same backend reads back to the same mesh. Obstacles stay out of the file, since they belong to the running app.
    [[nodiscard]] std::vector<std::uint8_t> encode() const;

    // Reads the bytes of a `.navmesh2d` file that the backend wrote, whose tiles keep the triangles that the file holds, so reading `delaunay` triangulates nothing. Throws `content::Error` with a sentence that names the file for bytes that are damaged or were not written by this backend and this version of Haylen.
    [[nodiscard]] static NavMesh2D decode(const Backend2D& backend, std::span<const std::uint8_t> bytes, std::string_view file);

    // What the backend of the mesh offers besides the nearest point and the paths.
    [[nodiscard]] const NavigationCapabilities2D& getCapabilities() const noexcept {
        return capabilities;
    }

    // Throws `core::ContractError` with `HAYLEN_RESULT_UNSUPPORTED` when the backend of the mesh does not name a capability that a call needs, with what the backend lacks as the end of the sentence, such as `finds no walls`.
    void requireCapability(bool named, std::string_view lacks) const;

    [[nodiscard]] const NavMeshSettings2D& getSettings() const noexcept;
    [[nodiscard]] const math::Rect2D& getBounds() const noexcept;
    [[nodiscard]] std::size_t getTileCount() const noexcept;
    [[nodiscard]] std::size_t getPolygonCount() const noexcept;

    // The names of the areas from area 1 on, and the area of a name. Throws `std::invalid_argument` for a name that the mesh does not hold.
    [[nodiscard]] const std::vector<std::string>& getAreas() const noexcept;
    [[nodiscard]] std::uint8_t getArea(std::string_view name) const;

    [[nodiscard]] std::optional<Location> findNearest(math::Vec2 point, const QueryOptions& options = kDefaultQuery) const;

    // Throws `std::invalid_argument` for a radius that is not a finite number of at least zero, or limits that keep no triangle or fewer than two points.
    [[nodiscard]] Path findPath(math::Vec2 start, math::Vec2 goal, const QueryOptions& options = kDefaultQuery) const;

    // Casts a ray along the mesh from the start toward the end, and returns nothing when it reaches the end. A start that is not within the search extents of the mesh is a hit at the start.
    [[nodiscard]] std::optional<NavRayHit2D> raycast(math::Vec2 start, math::Vec2 end, const QueryOptions& options = kDefaultQuery) const;

    // Moves from the start toward the end through the triangles along the way, sliding along the walls it meets, and returns where it stopped, or nothing when the start is off the mesh.
    [[nodiscard]] std::optional<Location> moveAlongSurface(math::Vec2 start, math::Vec2 end, const QueryOptions& options = kDefaultQuery) const;

    [[nodiscard]] std::optional<WallHit> findDistanceToWall(math::Vec2 point, float radius, const QueryOptions& options = kDefaultQuery) const;

    // Returns a point of the mesh where every unit of area is as likely as any other, or one within the radius of the center that the center reaches, or nothing for a mesh without triangles the filter passes.
    [[nodiscard]] std::optional<Location> findRandomPoint(math::Random& random, const QueryOptions& options = kDefaultQuery) const;
    [[nodiscard]] std::optional<Location> findRandomPointAround(math::Vec2 center, float radius, math::Random& random, const QueryOptions& options = kDefaultQuery) const;

    // The tiles that an obstacle touches rebuild in the next `update`. Throws `std::invalid_argument` for an obstacle beyond the `maxObstacles` of the settings, for a shape that is not finite or for sizes that are not finite numbers above zero.
    std::uint32_t addObstacle(const NavObstacle2D& obstacle);
    void setObstacle(std::uint32_t id, const NavObstacle2D& obstacle);
    bool removeObstacle(std::uint32_t id);
    [[nodiscard]] std::optional<NavObstacle2D> getObstacle(std::uint32_t id) const;
    [[nodiscard]] std::size_t getObstacleCount() const noexcept;

    // Links that the source of the build held keep the ids from 1 on in their order. A new link, or one removed, joins the mesh in the next `update`, which rebuilds no tile.
    std::uint32_t addLink(const NavLink2D& link);
    bool removeLink(std::uint32_t id);
    [[nodiscard]] std::optional<NavLink2D> getLink(std::uint32_t id) const;
    [[nodiscard]] std::size_t getLinkCount() const noexcept;

    // Builds the tiles that touch the area again from the geometry in the next `update`, such as after a wall fell. The links of the geometry stay out, since links belong to the mesh. Throws `std::invalid_argument` for an area outside the bounds of the mesh.
    void rebuild(std::shared_ptr<const SourceGeometry2D> source, const math::Rect2D& area);

    // Starts the rebuild of every tile that changed, each in a job of its own on the task pool, or on the calling thread without jobs, and puts the tiles that finished in place, which ends the polygon references of the tiles they replace.
    void update(core::JobSystem* jobs);

    // Calls back on the frame thread once no tile waits for its rebuild and every link joined the mesh, at once when nothing waits, with nothing or the failure of a rebuild that failed. The end of the owner or of the mesh drops the call, so it waits no more. A rebuild that fails while nothing waits throws its error on the frame thread, where it becomes an error of the engine.
    void whenUpToDate(std::function<void(core::Result<void>)> callback, core::Lifetime owner = {});
    [[nodiscard]] bool isUpToDate() const noexcept;
    [[nodiscard]] std::size_t getPendingTileCount() const noexcept;

    [[nodiscard]] Triangles getTriangles() const;

    // Draws the edges of the triangles, brighter along the walls and in another color between tiles, the links as lines from their start with a head at an end they lead to, and the obstacles, through a debug drawing of a canvas of 2D.
    void debugDraw(const debug::DebugDrawClient& target) const;

    // The options of a query that names none.
    static const QueryOptions kDefaultQuery;

    // The part of the mesh that its backend holds, which a crowd of the mesh asks for its own part.
    [[nodiscard]] const NavMeshBackend2D& getBackend() const noexcept {
        return *backend;
    }

  private:
    // Throws `std::invalid_argument` for settings out of their range and geometry without polygons, and `core::ContractError` for what the backend does not offer.
    static void requireBake(const Backend2D& backend, const SourceGeometry2D& source, const NavMeshSettings2D& settings);
    static void requirePoint(math::Vec2 point);
    static void requireObstacle(const NavObstacle2D& obstacle);

    std::unique_ptr<NavMeshBackend2D> backend;
    NavigationCapabilities2D capabilities;
};

} // namespace haylen::navigation2d

namespace haylen::core {

template <> struct EnumNames<navigation2d::NavMesh2D::Path::Status> : EnumTable<navigation2d::NavMesh2D::Path::Status> {
    static constexpr std::array<Entry, 3> kNames{{{"complete", Value::Complete}, {"partial", Value::Partial}, {"outside", Value::Outside}}};
};

} // namespace haylen::core
