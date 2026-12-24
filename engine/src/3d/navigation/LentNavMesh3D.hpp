#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>

#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/3d/navigation/NavMesh3DProvider.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::navigation3d {

// A navigation mesh of the engine lent through `haylen.navigation3d.NavMesh3D`, such as a mesh of the app that a plugin asks for paths or a mesh of the built-in backend that a backend of a plugin wraps. It checks every value of the plugin as the meshes of scripts do, rebuilds on the job system of the engine, and shares the mesh until its holder releases it.
class LentNavMesh3D final : public NavMesh3DProvider {
  public:
    // Lends the mesh and returns the object that its holder releases once.
    [[nodiscard]] static NavMesh3DClient lend(std::shared_ptr<NavMesh3D> lent, core::JobSystem* jobSystem);

    // Returns the navigation mesh behind a lent object, or null for one of another implementation, such as a mesh that a backend of a plugin made itself.
    [[nodiscard]] static std::shared_ptr<NavMesh3D> find(NavMesh3DClient object) noexcept;

    void encode(HaylenSink pieces) override;
    [[nodiscard]] NavMesh3DClient::Facts getFacts() noexcept override;
    void readAreas(HaylenSink areas) noexcept override;
    [[nodiscard]] NavMesh3DClient::Counts getCounts() noexcept override;
    [[nodiscard]] NavMesh3DClient::Location findNearest(math::Vec3 point, const NavMesh3DClient::Query& query) override;
    [[nodiscard]] NavMesh3DClient::PathFacts findPath(math::Vec3 start, math::Vec3 goal, const NavMesh3DClient::Query& query, HaylenSink points) override;
    [[nodiscard]] NavMesh3DClient::Hit raycast(math::Vec3 start, math::Vec3 end, const NavMesh3DClient::Query& query) override;
    [[nodiscard]] NavMesh3DClient::Location moveAlongSurface(math::Vec3 start, math::Vec3 end, const NavMesh3DClient::Query& query) override;
    [[nodiscard]] NavMesh3DClient::WallHit findDistanceToWall(math::Vec3 point, float radius, const NavMesh3DClient::Query& query) override;
    [[nodiscard]] NavMesh3DClient::Location findRandomPoint(std::uint64_t seed, const NavMesh3DClient::Query& query) override;
    [[nodiscard]] NavMesh3DClient::Location findRandomPointAround(math::Vec3 center, float radius, std::uint64_t seed, const NavMesh3DClient::Query& query) override;
    [[nodiscard]] std::uint32_t addObstacle(const NavMesh3DClient::Obstacle& obstacle) override;
    void setObstacle(std::uint32_t id, const NavMesh3DClient::Obstacle& obstacle) override;
    [[nodiscard]] bool removeObstacle(std::uint32_t id) override;
    [[nodiscard]] NavMesh3DClient::FoundObstacle getObstacle(std::uint32_t id) override;
    [[nodiscard]] std::uint32_t addLink(const Link3D& link) override;
    [[nodiscard]] bool removeLink(std::uint32_t id) override;
    [[nodiscard]] NavMesh3DClient::FoundLink getLink(std::uint32_t id) override;
    void rebuild(const NavGeometry3D& geometry, math::Box3D area) override;
    void update() override;
    void whenUpToDate(HaylenCallback done) noexcept override;
    void readTriangles(HaylenSink triangles) override;
    void drawDebug(debug::DebugDrawClient target) override;
    [[nodiscard]] Crowd3DClient createCrowd(const Crowd3DClient::Options& options) override;
    void release() noexcept override;

  private:
    LentNavMesh3D(std::shared_ptr<NavMesh3D> lent, core::JobSystem* jobSystem) noexcept : NavMesh3DProvider(this), mesh(std::move(lent)), jobs(jobSystem) {}

    [[nodiscard]] static std::function<void(core::Result<void>)> settleWith(HaylenCallback done);

    // Runs a query with the options of the plugin, whose values the mesh checks, and answers `invalid` for the values that it refuses.
    template <typename Query> auto ask(const NavMesh3DClient::Query& query, Query&& run) const;

    std::shared_ptr<NavMesh3D> mesh;
    core::JobSystem* jobs;
    core::LifetimeSource lifetime;
    NavLink3D answeredLink;
};

} // namespace haylen::navigation3d
