#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "haylen/2d/navigation/NavMeshBackend2D.hpp"
#include "haylen/core/Result.hpp"

namespace haylen::navigation2d::delaunay {

struct NavMeshState2D;

// The part of a navigation mesh that the backend `delaunay` holds: the clipped polygons and the triangles of its tiles with their links and obstacles, which rebuild on the task pool.
class NavMeshBackend2D final : public navigation2d::NavMeshBackend2D {
  public:
    explicit NavMeshBackend2D(std::shared_ptr<NavMeshState2D> value);
    ~NavMeshBackend2D() override;

    NavMeshBackend2D(const NavMeshBackend2D&) = delete;
    NavMeshBackend2D& operator=(const NavMeshBackend2D&) = delete;

    [[nodiscard]] std::vector<std::uint8_t> encode() const override;

    [[nodiscard]] const NavMeshSettings2D& getSettings() const noexcept override;
    [[nodiscard]] const math::Rect2D& getBounds() const noexcept override;
    [[nodiscard]] std::size_t getTileCount() const noexcept override;
    [[nodiscard]] std::size_t getPolygonCount() const noexcept override;
    [[nodiscard]] const std::vector<std::string>& getAreas() const noexcept override;

    [[nodiscard]] std::optional<NavMesh2D::Location> findNearest(math::Vec2 point, const NavMesh2D::QueryOptions& options) const override;
    [[nodiscard]] NavMesh2D::Path findPath(math::Vec2 start, math::Vec2 goal, const NavMesh2D::QueryOptions& options) const override;
    [[nodiscard]] std::optional<NavRayHit2D> raycast(math::Vec2 start, math::Vec2 end, const NavMesh2D::QueryOptions& options) const override;
    [[nodiscard]] std::optional<NavMesh2D::Location> moveAlongSurface(math::Vec2 start, math::Vec2 end, const NavMesh2D::QueryOptions& options) const override;
    [[nodiscard]] std::optional<NavMesh2D::WallHit> findDistanceToWall(math::Vec2 point, float radius, const NavMesh2D::QueryOptions& options) const override;
    [[nodiscard]] std::optional<NavMesh2D::Location> findRandomPoint(math::Random& random, const NavMesh2D::QueryOptions& options) const override;
    [[nodiscard]] std::optional<NavMesh2D::Location> findRandomPointAround(math::Vec2 center, float radius, math::Random& random, const NavMesh2D::QueryOptions& options) const override;

    [[nodiscard]] std::uint32_t addObstacle(const NavObstacle2D& obstacle) override;
    void setObstacle(std::uint32_t id, const NavObstacle2D& obstacle) override;
    bool removeObstacle(std::uint32_t id) override;
    [[nodiscard]] std::optional<NavObstacle2D> getObstacle(std::uint32_t id) const override;
    [[nodiscard]] std::size_t getObstacleCount() const noexcept override;

    [[nodiscard]] std::uint32_t addLink(const NavLink2D& link) override;
    bool removeLink(std::uint32_t id) override;
    [[nodiscard]] std::optional<NavLink2D> getLink(std::uint32_t id) const override;
    [[nodiscard]] std::size_t getLinkCount() const noexcept override;

    void rebuild(std::shared_ptr<const SourceGeometry2D> source, const math::Rect2D& area) override;
    void update(core::JobSystem* jobs) override;
    void whenUpToDate(std::function<void(core::Result<void>)> callback, core::Lifetime owner) override;
    [[nodiscard]] std::size_t getPendingTileCount() const noexcept override;
    [[nodiscard]] bool isUpToDate() const noexcept override;

    [[nodiscard]] NavMesh2D::Triangles getTriangles() const override;
    void debugDraw(const debug::DebugDrawClient& target) const override;

    [[nodiscard]] std::unique_ptr<navigation2d::CrowdBackend2D> createCrowd(const Crowd2D::Options& options) const override;

  private:
    std::shared_ptr<NavMeshState2D> state;
};

} // namespace haylen::navigation2d::delaunay
