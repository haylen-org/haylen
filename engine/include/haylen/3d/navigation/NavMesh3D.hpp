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

#include "haylen/3d/navigation/NavLink3D.hpp"
#include "haylen/3d/navigation/NavMeshSettings3D.hpp"
#include "haylen/3d/navigation/NavObstacle3D.hpp"
#include "haylen/3d/navigation/NavQueryFilter3D.hpp"
#include "haylen/3d/navigation/NavRayHit3D.hpp"
#include "haylen/3d/navigation/NavigationCapabilities3D.hpp"
#include "haylen/3d/navigation/SourceGeometry3D.hpp"
#include "haylen/assets/SharedAsset.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::debug {
class DebugDrawClient;
}

namespace haylen::navigation3d {

class Backend3D;
class NavMeshBackend3D;

// A navigation mesh of 3D: the walkable surface of a world as convex polygons in tiles, baked from a `SourceGeometry3D` for one size of agent by a `Backend3D`, with the off-mesh links that cross its gaps and the obstacles that carve it while they stand. Queries find paths, the nearest point, rays along the surface and random points, in meters, on the frame thread. Bakes and the rebuilds of tiles run on the task pool, and their tiles take their place on the frame thread in `update`, so a query never waits for a bake and never sees half of one. The mesh checks every value and hands it to the part that its backend made for it. A mesh moves but does not copy.
class NavMesh3D final : public assets::SharedAsset<NavMesh3D> {
  public:
    // A polygon of the mesh. A reference stays valid until its tile rebuilds.
    using PolygonRef = std::uint64_t;

    // Where a query searches and what it may cross. Points within `searchExtents` of the mesh, half the size of a box around them, snap to it. A path search visits at most `maxNodes` polygons and keeps at most `maxPolygons` of them and `maxPoints` points, and a search that runs out of any of them answers with the partial path it found.
    struct QueryOptions {
        const NavQueryFilter3D* filter = nullptr;
        math::Vec3 searchExtents{2.0F, 4.0F, 2.0F};
        std::size_t maxNodes = 4096;
        std::size_t maxPolygons = 1024;
        std::size_t maxPoints = 256;

        // Throws `std::invalid_argument` for search extents that are negative or not finite.
        void validate() const;
    };

    // A point on the mesh, its polygon and the area of that polygon.
    struct Location {
        math::Vec3 position;
        PolygonRef polygon = 0;
        std::uint8_t area = 0;
    };

    // The straight path from the start to the goal along the corridor of polygons, turning only at corners. The item of `links` at a point is the link that starts there, or 0. A `Partial` path ends at the point of the mesh closest to the goal that the start reaches, because the goal is cut off or the search ran out, and an `Outside` path has no points, because the start or the goal is not within the search extents of the mesh.
    struct Path {
        enum class Status : std::uint8_t {
            Complete,
            Partial,
            Outside,
        };

        std::vector<math::Vec3> points;
        std::vector<std::uint32_t> links;
        Status status = Status::Complete;
        float length = 0.0F;
    };

    // The closest wall within the radius of a point, with its distance, the closest point on it and the direction from it toward the point, zero for a point on the wall itself.
    struct WallHit {
        float distance = 0.0F;
        math::Vec3 position;
        math::Vec3 normal;
    };

    // The triangles of the surface of the mesh, three corners each with its area, such as to draw the mesh.
    struct Triangles {
        std::vector<math::Vec3> corners;
        std::vector<std::uint8_t> areas;
    };

    using BuildCallback = std::function<void(core::Result<NavMesh3D>)>;

    // Describes the type for the type registry, whose objects plugins and scripts hand to each other.
    static void describe(core::TypeBuilder<NavMesh3D>& type);

    // Takes the part that a backend made, such as a mesh that a backend of a plugin baked itself. Throws `std::invalid_argument` for an empty part.
    explicit NavMesh3D(std::unique_ptr<NavMeshBackend3D> value);
    NavMesh3D(NavMesh3D&& other) noexcept;
    NavMesh3D& operator=(NavMesh3D&& other) noexcept;
    ~NavMesh3D();

    // Bakes the geometry with the settings and the backend on the calling thread. Throws `std::invalid_argument` for settings out of their range, geometry without triangles or a tile whose polygons do not fit in one tile.
    [[nodiscard]] static NavMesh3D build(const Backend3D& backend, const SourceGeometry3D& source, const NavMeshSettings3D& settings);

    // Bakes on the task pool with the backend, which `recast` spreads over a job for each tile, and calls back on the frame thread with the mesh or the error. The end of the owner cancels the build and drops the call. Settings out of their range and geometry without triangles throw at once.
    static void buildAsync(core::JobSystem& jobs, const Backend3D& backend, std::shared_ptr<const SourceGeometry3D> source, const NavMeshSettings3D& settings, BuildCallback callback, core::Lifetime owner = {});

    // Writes the mesh as the bytes of a `.navmesh3d` file of its backend, which `decode` with the same backend reads back to the same mesh. Obstacles stay out of the file, since they belong to the running app.
    [[nodiscard]] std::vector<std::uint8_t> encode() const;

    // Reads the bytes of a `.navmesh3d` file that the backend wrote. Throws `content::Error` with a sentence that names the file for bytes that are damaged or were not written by this backend and this version of Haylen.
    [[nodiscard]] static NavMesh3D decode(const Backend3D& backend, std::span<const std::uint8_t> bytes, std::string_view file);

    // What the backend of the mesh offers besides the nearest point and the paths.
    [[nodiscard]] const NavigationCapabilities3D& getCapabilities() const noexcept {
        return capabilities;
    }

    // Throws `core::ContractError` with `HAYLEN_RESULT_UNSUPPORTED` when the backend of the mesh does not name a capability that a call needs, with what the backend lacks as the end of the sentence, such as `finds no walls`.
    void requireCapability(bool named, std::string_view lacks) const;

    [[nodiscard]] const NavMeshSettings3D& getSettings() const noexcept;
    [[nodiscard]] const math::Box3D& getBounds() const noexcept;
    [[nodiscard]] std::size_t getTileCount() const noexcept;
    [[nodiscard]] std::size_t getPolygonCount() const noexcept;

    // The names of the areas from area 1 on, and the area of a name. Throws `std::invalid_argument` for a name that the mesh does not hold.
    [[nodiscard]] const std::vector<std::string>& getAreas() const noexcept;
    [[nodiscard]] std::uint8_t getArea(std::string_view name) const;

    [[nodiscard]] std::optional<Location> findNearest(math::Vec3 point, const QueryOptions& options = kDefaultQuery) const;

    [[nodiscard]] Path findPath(math::Vec3 start, math::Vec3 goal, const QueryOptions& options = kDefaultQuery) const;

    // Casts a ray along the surface from the start toward the end seen from above, and returns nothing when it reaches the end. A start that is not within the search extents of the mesh is a hit at the start.
    [[nodiscard]] std::optional<NavRayHit3D> raycast(math::Vec3 start, math::Vec3 end, const QueryOptions& options = kDefaultQuery) const;

    // Moves from the start toward the end along the surface, sliding along the walls it meets, and returns where it stopped, or nothing when the start is off the mesh.
    [[nodiscard]] std::optional<Location> moveAlongSurface(math::Vec3 start, math::Vec3 end, const QueryOptions& options = kDefaultQuery) const;

    [[nodiscard]] std::optional<WallHit> findDistanceToWall(math::Vec3 point, float radius, const QueryOptions& options = kDefaultQuery) const;

    // Returns a point of the mesh where every square meter is as likely as any other, or one within the radius of the center that the center reaches, or nothing for a mesh without polygons the filter passes.
    [[nodiscard]] std::optional<Location> findRandomPoint(math::Random& random, const QueryOptions& options = kDefaultQuery) const;
    [[nodiscard]] std::optional<Location> findRandomPointAround(math::Vec3 center, float radius, math::Random& random, const QueryOptions& options = kDefaultQuery) const;

    // Obstacles need a mesh baked with `obstacles`. Their tiles rebuild in the next `update`. Throws `std::invalid_argument` on a mesh without obstacles, for an obstacle beyond its limit or for sizes that are not finite numbers above zero.
    std::uint32_t addObstacle(const NavObstacle3D& obstacle);
    void setObstacle(std::uint32_t id, const NavObstacle3D& obstacle);
    bool removeObstacle(std::uint32_t id);
    [[nodiscard]] std::optional<NavObstacle3D> getObstacle(std::uint32_t id) const;
    [[nodiscard]] std::size_t getObstacleCount() const noexcept;

    // Links that the source of the bake held keep the ids from 1 on in their order. A new link, or one removed, rebuilds the tile of its start in the next `update`.
    std::uint32_t addLink(const NavLink3D& link);
    bool removeLink(std::uint32_t id);
    [[nodiscard]] std::optional<NavLink3D> getLink(std::uint32_t id) const;
    [[nodiscard]] std::size_t getLinkCount() const noexcept;

    // Bakes the tiles that touch the bounds again from the geometry in the next `update`, such as after a wall fell. The links of the geometry stay out, since links belong to the mesh. Throws `std::invalid_argument` for bounds outside the bounds the mesh was baked for.
    void rebuild(std::shared_ptr<const SourceGeometry3D> source, const math::Box3D& area);

    // Starts the rebuild of every tile that changed, each in a job of its own on the task pool, or on the calling thread without jobs, and puts the tiles that finished in place, which ends the polygon references of the tiles they replace.
    void update(core::JobSystem* jobs);

    // Calls back on the frame thread once no tile waits for its rebuild, at once when none does, with nothing or the failure of a rebuild that failed. The end of the owner or of the mesh drops the call, so it waits no more. A rebuild that fails while nothing waits throws its error on the frame thread, where it becomes an error of the engine.
    void whenUpToDate(std::function<void(core::Result<void>)> callback, core::Lifetime owner = {});
    [[nodiscard]] bool isUpToDate() const noexcept;
    [[nodiscard]] std::size_t getPendingTileCount() const noexcept;

    [[nodiscard]] Triangles getTriangles() const;

    // Draws the edges of the polygons, brighter along the walls and in another color between tiles, the links as arcs from their start with a head at an end they lead to, and the obstacles, in meters through a debug drawing of a view of 3D.
    void debugDraw(const debug::DebugDrawClient& target) const;

    // The options of a query that names none.
    static const QueryOptions kDefaultQuery;

    // The part of the mesh that its backend holds, which a crowd of the mesh asks for its own part.
    [[nodiscard]] const NavMeshBackend3D& getBackend() const noexcept {
        return *backend;
    }

  private:
    // Throws `std::invalid_argument` for settings out of their range and geometry without triangles, and `core::ContractError` for what the backend does not offer.
    static void requireBake(const Backend3D& backend, const SourceGeometry3D& source, const NavMeshSettings3D& settings);
    void requireObstacle(const NavObstacle3D& obstacle) const;

    std::unique_ptr<NavMeshBackend3D> backend;
    NavigationCapabilities3D capabilities;
};

} // namespace haylen::navigation3d

namespace haylen::core {

template <> struct EnumNames<navigation3d::NavMesh3D::Path::Status> : EnumTable<navigation3d::NavMesh3D::Path::Status> {
    static constexpr std::array<Entry, 3> kNames{{{"complete", Value::Complete}, {"partial", Value::Partial}, {"outside", Value::Outside}}};
};

} // namespace haylen::core
