#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "haylen/3d/navigation/NavMeshBackend3D.hpp"
#include "haylen/core/Result.hpp"

namespace haylen::navigation3d::recast {

struct NavMeshState3D;

// The part of a navigation mesh that the backend `recast` holds: the tiles of Detour with their stored layers, links and obstacles, which rebuild on the task pool.
class NavMeshBackend3D final : public navigation3d::NavMeshBackend3D {
  public:
    explicit NavMeshBackend3D(std::shared_ptr<NavMeshState3D> value);
    ~NavMeshBackend3D() override;

    NavMeshBackend3D(const NavMeshBackend3D&) = delete;
    NavMeshBackend3D& operator=(const NavMeshBackend3D&) = delete;

    [[nodiscard]] std::vector<std::uint8_t> encode() const override;

    [[nodiscard]] const NavMeshSettings3D& getSettings() const noexcept override;
    [[nodiscard]] const math::Box3D& getBounds() const noexcept override;
    [[nodiscard]] std::size_t getTileCount() const noexcept override;
    [[nodiscard]] std::size_t getPolygonCount() const noexcept override;
    [[nodiscard]] const std::vector<std::string>& getAreas() const noexcept override;

    [[nodiscard]] std::optional<NavMesh3D::Location> findNearest(math::Vec3 point, const NavMesh3D::QueryOptions& options) const override;
    [[nodiscard]] NavMesh3D::Path findPath(math::Vec3 start, math::Vec3 goal, const NavMesh3D::QueryOptions& options) const override;
    [[nodiscard]] std::optional<NavRayHit3D> raycast(math::Vec3 start, math::Vec3 end, const NavMesh3D::QueryOptions& options) const override;
    [[nodiscard]] std::optional<NavMesh3D::Location> moveAlongSurface(math::Vec3 start, math::Vec3 end, const NavMesh3D::QueryOptions& options) const override;
    [[nodiscard]] std::optional<NavMesh3D::WallHit> findDistanceToWall(math::Vec3 point, float radius, const NavMesh3D::QueryOptions& options) const override;
    [[nodiscard]] std::optional<NavMesh3D::Location> findRandomPoint(math::Random& random, const NavMesh3D::QueryOptions& options) const override;
    [[nodiscard]] std::optional<NavMesh3D::Location> findRandomPointAround(math::Vec3 center, float radius, math::Random& random, const NavMesh3D::QueryOptions& options) const override;

    [[nodiscard]] std::uint32_t addObstacle(const NavObstacle3D& obstacle) override;
    void setObstacle(std::uint32_t id, const NavObstacle3D& obstacle) override;
    bool removeObstacle(std::uint32_t id) override;
    [[nodiscard]] std::optional<NavObstacle3D> getObstacle(std::uint32_t id) const override;
    [[nodiscard]] std::size_t getObstacleCount() const noexcept override;

    [[nodiscard]] std::uint32_t addLink(const NavLink3D& link) override;
    bool removeLink(std::uint32_t id) override;
    [[nodiscard]] std::optional<NavLink3D> getLink(std::uint32_t id) const override;
    [[nodiscard]] std::size_t getLinkCount() const noexcept override;

    void rebuild(std::shared_ptr<const SourceGeometry3D> source, const math::Box3D& area) override;
    void update(core::JobSystem* jobs) override;
    void whenUpToDate(std::function<void(core::Result<void>)> callback, core::Lifetime owner) override;
    [[nodiscard]] std::size_t getPendingTileCount() const noexcept override;
    [[nodiscard]] bool isUpToDate() const noexcept override;

    [[nodiscard]] NavMesh3D::Triangles getTriangles() const override;
    void debugDraw(const debug::DebugDrawClient& target) const override;

    [[nodiscard]] std::unique_ptr<navigation3d::CrowdBackend3D> createCrowd(const Crowd3D::Options& options) const override;

  private:
    // The polygons that a query keeps, never more than the most that a search visits.
    [[nodiscard]] static std::size_t getPolygonRoom(const NavMesh3D::QueryOptions& options) noexcept;

    std::shared_ptr<NavMeshState3D> state;
};

} // namespace haylen::navigation3d::recast
