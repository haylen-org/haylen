#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/3d/navigation/NavLink3D.hpp"
#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/3d/navigation/NavMeshSettings3D.hpp"
#include "haylen/3d/navigation/NavObstacle3D.hpp"
#include "haylen/3d/navigation/NavRayHit3D.hpp"
#include "haylen/3d/navigation/NavigationCapabilities3D.hpp"
#include "haylen/3d/navigation/SourceGeometry3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::debug {
class DebugDrawClient;
}

namespace haylen::navigation3d {

class CrowdBackend3D;

// The part of a navigation mesh of 3D that its backend holds: its polygons, links and obstacles, the queries over them and the rebuilds of its tiles. `NavMesh3D` checks every value before it calls the backend, on the frame thread, and names the links and obstacles by the ids that the backend gives them.
class NavMeshBackend3D {
  public:
    virtual ~NavMeshBackend3D() = default;

    // What the mesh offers besides the nearest point and the paths, which is everything unless its backend is one of the plugin contract, which names what it offers. `NavMesh3D` calls no function of a capability that is not named.
    [[nodiscard]] virtual NavigationCapabilities3D getCapabilities() const noexcept;

    [[nodiscard]] virtual std::vector<std::uint8_t> encode() const = 0;

    [[nodiscard]] virtual const NavMeshSettings3D& getSettings() const noexcept = 0;
    [[nodiscard]] virtual const math::Box3D& getBounds() const noexcept = 0;
    [[nodiscard]] virtual std::size_t getTileCount() const noexcept = 0;
    [[nodiscard]] virtual std::size_t getPolygonCount() const noexcept = 0;
    [[nodiscard]] virtual const std::vector<std::string>& getAreas() const noexcept = 0;

    [[nodiscard]] virtual std::optional<NavMesh3D::Location> findNearest(math::Vec3 point, const NavMesh3D::QueryOptions& options) const = 0;
    [[nodiscard]] virtual NavMesh3D::Path findPath(math::Vec3 start, math::Vec3 goal, const NavMesh3D::QueryOptions& options) const = 0;
    [[nodiscard]] virtual std::optional<NavRayHit3D> raycast(math::Vec3 start, math::Vec3 end, const NavMesh3D::QueryOptions& options) const = 0;
    [[nodiscard]] virtual std::optional<NavMesh3D::Location> moveAlongSurface(math::Vec3 start, math::Vec3 end, const NavMesh3D::QueryOptions& options) const = 0;
    [[nodiscard]] virtual std::optional<NavMesh3D::WallHit> findDistanceToWall(math::Vec3 point, float radius, const NavMesh3D::QueryOptions& options) const = 0;
    [[nodiscard]] virtual std::optional<NavMesh3D::Location> findRandomPoint(math::Random& random, const NavMesh3D::QueryOptions& options) const = 0;
    [[nodiscard]] virtual std::optional<NavMesh3D::Location> findRandomPointAround(math::Vec3 center, float radius, math::Random& random, const NavMesh3D::QueryOptions& options) const = 0;

    // Obstacles carve a mesh baked with `obstacles`, and their tiles rebuild in the next `update`.
    [[nodiscard]] virtual std::uint32_t addObstacle(const NavObstacle3D& obstacle) = 0;
    virtual void setObstacle(std::uint32_t id, const NavObstacle3D& obstacle) = 0;
    virtual bool removeObstacle(std::uint32_t id) = 0;
    [[nodiscard]] virtual std::optional<NavObstacle3D> getObstacle(std::uint32_t id) const = 0;
    [[nodiscard]] virtual std::size_t getObstacleCount() const noexcept = 0;

    // The links of the geometry of the bake take the ids from 1 on in their order.
    [[nodiscard]] virtual std::uint32_t addLink(const NavLink3D& link) = 0;
    virtual bool removeLink(std::uint32_t id) = 0;
    [[nodiscard]] virtual std::optional<NavLink3D> getLink(std::uint32_t id) const = 0;
    [[nodiscard]] virtual std::size_t getLinkCount() const noexcept = 0;

    virtual void rebuild(std::shared_ptr<const SourceGeometry3D> source, const math::Box3D& area) = 0;
    virtual void update(core::JobSystem* jobs) = 0;
    virtual void whenUpToDate(std::function<void(core::Result<void>)> callback, core::Lifetime owner) = 0;
    [[nodiscard]] virtual std::size_t getPendingTileCount() const noexcept = 0;
    // Tells whether no tile waits for its rebuild and every link joined the mesh.
    [[nodiscard]] virtual bool isUpToDate() const noexcept = 0;

    [[nodiscard]] virtual NavMesh3D::Triangles getTriangles() const = 0;
    virtual void debugDraw(const debug::DebugDrawClient& target) const = 0;

    // Makes the part of a crowd that walks this mesh, with checked options. The crowd may outlive the mesh, so its part keeps what it needs of the mesh alive.
    [[nodiscard]] virtual std::unique_ptr<CrowdBackend3D> createCrowd(const Crowd3D::Options& options) const = 0;
};

} // namespace haylen::navigation3d
