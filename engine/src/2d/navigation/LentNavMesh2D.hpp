#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/2d/navigation/NavMesh2DProvider.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::navigation2d {

// A navigation mesh of the engine lent through `haylen.navigation2d.NavMesh2D`, such as a mesh of the app that a plugin asks for paths or a mesh of the built-in backend that a backend of a plugin wraps. It checks every value of the plugin as the meshes of scripts do, rebuilds on the job system of the engine, and shares the mesh until its holder releases it.
class LentNavMesh2D final : public NavMesh2DProvider {
  public:
    // Lends the mesh and returns the object that its holder releases once.
    [[nodiscard]] static NavMesh2DClient lend(std::shared_ptr<NavMesh2D> lent, core::JobSystem* jobSystem);

    // Returns the navigation mesh behind a lent object, or null for one of another implementation, such as a mesh that a backend of a plugin made itself.
    [[nodiscard]] static std::shared_ptr<NavMesh2D> find(NavMesh2DClient object) noexcept;

    void encode(HaylenSink pieces) override;
    [[nodiscard]] NavMesh2DClient::Facts getFacts() noexcept override;
    void readAreas(HaylenSink areas) noexcept override;
    [[nodiscard]] NavMesh2DClient::Counts getCounts() noexcept override;
    [[nodiscard]] NavMesh2DClient::Location findNearest(math::Vec2 point, const NavMesh2DClient::Query& query) override;
    [[nodiscard]] NavMesh2DClient::PathFacts findPath(math::Vec2 start, math::Vec2 goal, const NavMesh2DClient::Query& query, HaylenSink points) override;
    [[nodiscard]] NavMesh2DClient::Hit raycast(math::Vec2 start, math::Vec2 end, const NavMesh2DClient::Query& query) override;
    [[nodiscard]] NavMesh2DClient::Location moveAlongSurface(math::Vec2 start, math::Vec2 end, const NavMesh2DClient::Query& query) override;
    [[nodiscard]] NavMesh2DClient::WallHit findDistanceToWall(math::Vec2 point, float radius, const NavMesh2DClient::Query& query) override;
    [[nodiscard]] NavMesh2DClient::Location findRandomPoint(std::uint64_t seed, const NavMesh2DClient::Query& query) override;
    [[nodiscard]] NavMesh2DClient::Location findRandomPointAround(math::Vec2 center, float radius, std::uint64_t seed, const NavMesh2DClient::Query& query) override;
    [[nodiscard]] std::uint32_t addObstacle(const NavMesh2DClient::Obstacle& obstacle) override;
    void setObstacle(std::uint32_t id, const NavMesh2DClient::Obstacle& obstacle) override;
    [[nodiscard]] bool removeObstacle(std::uint32_t id) override;
    [[nodiscard]] NavMesh2DClient::FoundObstacle getObstacle(std::uint32_t id) override;
    [[nodiscard]] std::uint32_t addLink(const Link2D& link) override;
    [[nodiscard]] bool removeLink(std::uint32_t id) override;
    [[nodiscard]] NavMesh2DClient::FoundLink getLink(std::uint32_t id) override;
    void rebuild(const NavGeometry2D& geometry, math::Rect2D area) override;
    void update() override;
    void whenUpToDate(HaylenCallback done) noexcept override;
    void readTriangles(HaylenSink triangles) override;
    void drawDebug(debug::DebugDrawClient target) override;
    [[nodiscard]] Crowd2DClient createCrowd(const Crowd2DClient::Options& options) override;
    void release() noexcept override;

  private:
    LentNavMesh2D(std::shared_ptr<NavMesh2D> lent, core::JobSystem* jobSystem) noexcept : NavMesh2DProvider(this), mesh(std::move(lent)), jobs(jobSystem) {}

    [[nodiscard]] static std::function<void(core::Result<void>)> settleWith(HaylenCallback done);

    // Runs a query with the options of the plugin, whose values the mesh checks, and answers `invalid` for the values that it refuses.
    template <typename Query> auto ask(const NavMesh2DClient::Query& query, Query&& run) const;

    std::shared_ptr<NavMesh2D> mesh;
    core::JobSystem* jobs;
    core::LifetimeSource lifetime;
    NavLink2D answeredLink;
    std::vector<float> answeredPoints;
};

} // namespace haylen::navigation2d
