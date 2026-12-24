#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "haylen/2d/navigation/Crowd2D.hpp"
#include "haylen/2d/navigation/NavLink2D.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/2d/navigation/NavMeshSettings2D.hpp"
#include "haylen/2d/navigation/NavObstacle2D.hpp"
#include "haylen/2d/navigation/NavRayHit2D.hpp"
#include "haylen/2d/navigation/NavigationCapabilities2D.hpp"
#include "haylen/2d/navigation/SourceGeometry2D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::debug {
class DebugDrawClient;
}

namespace haylen::navigation2d {

class CrowdBackend2D;

// The part of a navigation mesh of 2D that its backend holds: its triangles, links and obstacles, the queries over them and the rebuilds of its tiles. `NavMesh2D` checks every value before it calls the backend, on the frame thread, and names the links and obstacles by the ids that the backend gives them.
class NavMeshBackend2D {
  public:
    virtual ~NavMeshBackend2D() = default;

    // What the mesh offers besides the nearest point and the paths, which is everything unless its backend is one of the plugin contract, which names what it offers. `NavMesh2D` calls no function of a capability that is not named.
    [[nodiscard]] virtual NavigationCapabilities2D getCapabilities() const noexcept;

    [[nodiscard]] virtual std::vector<std::uint8_t> encode() const = 0;

    [[nodiscard]] virtual const NavMeshSettings2D& getSettings() const noexcept = 0;
    [[nodiscard]] virtual const math::Rect2D& getBounds() const noexcept = 0;
    [[nodiscard]] virtual std::size_t getTileCount() const noexcept = 0;
    [[nodiscard]] virtual std::size_t getPolygonCount() const noexcept = 0;
    [[nodiscard]] virtual const std::vector<std::string>& getAreas() const noexcept = 0;

    [[nodiscard]] virtual std::optional<NavMesh2D::Location> findNearest(math::Vec2 point, const NavMesh2D::QueryOptions& options) const = 0;
    [[nodiscard]] virtual NavMesh2D::Path findPath(math::Vec2 start, math::Vec2 goal, const NavMesh2D::QueryOptions& options) const = 0;
    [[nodiscard]] virtual std::optional<NavRayHit2D> raycast(math::Vec2 start, math::Vec2 end, const NavMesh2D::QueryOptions& options) const = 0;
    [[nodiscard]] virtual std::optional<NavMesh2D::Location> moveAlongSurface(math::Vec2 start, math::Vec2 end, const NavMesh2D::QueryOptions& options) const = 0;
    [[nodiscard]] virtual std::optional<NavMesh2D::WallHit> findDistanceToWall(math::Vec2 point, float radius, const NavMesh2D::QueryOptions& options) const = 0;
    [[nodiscard]] virtual std::optional<NavMesh2D::Location> findRandomPoint(math::Random& random, const NavMesh2D::QueryOptions& options) const = 0;
    [[nodiscard]] virtual std::optional<NavMesh2D::Location> findRandomPointAround(math::Vec2 center, float radius, math::Random& random, const NavMesh2D::QueryOptions& options) const = 0;

    // The tiles that an obstacle touches rebuild in the next `update`.
    [[nodiscard]] virtual std::uint32_t addObstacle(const NavObstacle2D& obstacle) = 0;
    virtual void setObstacle(std::uint32_t id, const NavObstacle2D& obstacle) = 0;
    virtual bool removeObstacle(std::uint32_t id) = 0;
    [[nodiscard]] virtual std::optional<NavObstacle2D> getObstacle(std::uint32_t id) const = 0;
    [[nodiscard]] virtual std::size_t getObstacleCount() const noexcept = 0;

    // The links of the geometry of the bake take the ids from 1 on in their order.
    [[nodiscard]] virtual std::uint32_t addLink(const NavLink2D& link) = 0;
    virtual bool removeLink(std::uint32_t id) = 0;
    [[nodiscard]] virtual std::optional<NavLink2D> getLink(std::uint32_t id) const = 0;
    [[nodiscard]] virtual std::size_t getLinkCount() const noexcept = 0;

    virtual void rebuild(std::shared_ptr<const SourceGeometry2D> source, const math::Rect2D& area) = 0;
    virtual void update(core::JobSystem* jobs) = 0;
    virtual void whenUpToDate(std::function<void(core::Result<void>)> callback, core::Lifetime owner) = 0;
    [[nodiscard]] virtual std::size_t getPendingTileCount() const noexcept = 0;

    // Tells whether no tile waits for its rebuild and every link joined the mesh.
    [[nodiscard]] virtual bool isUpToDate() const noexcept = 0;

    [[nodiscard]] virtual NavMesh2D::Triangles getTriangles() const = 0;
    virtual void debugDraw(const debug::DebugDrawClient& target) const = 0;

    // Makes the part of a crowd that walks this mesh, with checked options. The crowd may outlive the mesh, so its part keeps what it needs of the mesh alive.
    [[nodiscard]] virtual std::unique_ptr<CrowdBackend2D> createCrowd(const Crowd2D::Options& options) const = 0;
};

} // namespace haylen::navigation2d
