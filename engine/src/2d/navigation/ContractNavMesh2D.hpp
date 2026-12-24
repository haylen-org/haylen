#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/navigation/NavMesh2DClient.hpp"
#include "haylen/2d/navigation/NavMeshBackend2D.hpp"
#include "haylen/2d/navigation/NavigationCapabilities2D.hpp"
#include "haylen/core/Result.hpp"
#include "navigation/UpdateWaits.hpp"

namespace haylen::navigation2d {

// The part of a navigation mesh that a backend of a plugin made, which reaches it through `haylen.navigation2d.NavMesh2D` and lets it go as it ends. What the mesh keeps from its bake on is read once as the mesh arrives.
class ContractNavMesh2D final : public NavMeshBackend2D {
  public:
    ContractNavMesh2D(NavMesh2DClient mesh, const NavigationCapabilities2D& offered, std::string_view name);
    ~ContractNavMesh2D() override;

    ContractNavMesh2D(const ContractNavMesh2D&) = delete;
    ContractNavMesh2D& operator=(const ContractNavMesh2D&) = delete;

    [[nodiscard]] NavigationCapabilities2D getCapabilities() const noexcept override;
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

    [[nodiscard]] std::unique_ptr<CrowdBackend2D> createCrowd(const Crowd2D::Options& options) const override;

  private:
    // Whether anything of the mesh ever changes, without which its backend writes no `update` and nobody waits.
    [[nodiscard]] bool isChanging() const noexcept;

    NavMesh2DClient client;
    NavigationCapabilities2D capabilities;
    std::string described;
    NavMeshSettings2D settings;
    math::Rect2D bounds;
    std::size_t tileCount = 0;
    std::vector<std::string> areas;
    navigation::UpdateWaits waits;
};

} // namespace haylen::navigation2d
