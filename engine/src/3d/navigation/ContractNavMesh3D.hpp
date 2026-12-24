#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/navigation/NavMesh3DClient.hpp"
#include "haylen/3d/navigation/NavMeshBackend3D.hpp"
#include "haylen/3d/navigation/NavigationCapabilities3D.hpp"
#include "haylen/core/Result.hpp"
#include "navigation/UpdateWaits.hpp"

namespace haylen::navigation3d {

// The part of a navigation mesh that a backend of a plugin made, which reaches it through `haylen.navigation3d.NavMesh3D` and lets it go as it ends. What the mesh keeps from its bake on is read once as the mesh arrives.
class ContractNavMesh3D final : public NavMeshBackend3D {
  public:
    ContractNavMesh3D(NavMesh3DClient mesh, const NavigationCapabilities3D& offered, std::string_view name);
    ~ContractNavMesh3D() override;

    ContractNavMesh3D(const ContractNavMesh3D&) = delete;
    ContractNavMesh3D& operator=(const ContractNavMesh3D&) = delete;

    [[nodiscard]] NavigationCapabilities3D getCapabilities() const noexcept override;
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

    [[nodiscard]] std::unique_ptr<CrowdBackend3D> createCrowd(const Crowd3D::Options& options) const override;

  private:
    // Whether anything of the mesh ever changes, without which its backend writes no `update` and nobody waits.
    [[nodiscard]] bool isChanging() const noexcept;

    NavMesh3DClient client;
    NavigationCapabilities3D capabilities;
    std::string described;
    NavMeshSettings3D settings;
    math::Box3D bounds;
    std::size_t tileCount = 0;
    std::vector<std::string> areas;
    navigation::UpdateWaits waits;
};

} // namespace haylen::navigation3d
