// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `6e51da88d6f9545acb50937b6d6fd98d1988386b15fe0ea92fff1b1fd30ff380`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/2d/navigation/Crowd2DClient.hpp"
#include "haylen/2d/navigation/Link2D.hpp"
#include "haylen/2d/navigation/NavGeometry2D.hpp"
#include "haylen/2d/navigation/NavMesh2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::navigation2d {

// The base of an implementation of `haylen.navigation2d.NavMesh2D`, whose object fills the table of the contract with the functions of the class.
class NavMesh2DProvider {
  public:
    virtual ~NavMesh2DProvider() = default;

    NavMesh2DProvider(const NavMesh2DProvider&) = delete;
    NavMesh2DProvider& operator=(const NavMesh2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] NavMesh2DClient getClient() noexcept {
        return NavMesh2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static NavMesh2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<NavMesh2DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void encode(HaylenSink pieces) = 0;
    [[nodiscard]] virtual NavMesh2DClient::Facts getFacts() noexcept = 0;
    virtual void readAreas(HaylenSink areas) noexcept = 0;
    [[nodiscard]] virtual NavMesh2DClient::Counts getCounts() noexcept = 0;
    [[nodiscard]] virtual NavMesh2DClient::Location findNearest(haylen::math::Vec2 point, const NavMesh2DClient::Query& query) = 0;
    [[nodiscard]] virtual NavMesh2DClient::PathFacts findPath(haylen::math::Vec2 start, haylen::math::Vec2 goal, const NavMesh2DClient::Query& query, HaylenSink points) = 0;
    [[nodiscard]] virtual NavMesh2DClient::Hit raycast(haylen::math::Vec2 start, haylen::math::Vec2 end, const NavMesh2DClient::Query& query) = 0;
    [[nodiscard]] virtual NavMesh2DClient::Location moveAlongSurface(haylen::math::Vec2 start, haylen::math::Vec2 end, const NavMesh2DClient::Query& query) = 0;
    [[nodiscard]] virtual NavMesh2DClient::WallHit findDistanceToWall(haylen::math::Vec2 point, float radius, const NavMesh2DClient::Query& query) = 0;
    [[nodiscard]] virtual NavMesh2DClient::Location findRandomPoint(std::uint64_t seed, const NavMesh2DClient::Query& query) = 0;
    [[nodiscard]] virtual NavMesh2DClient::Location findRandomPointAround(haylen::math::Vec2 center, float radius, std::uint64_t seed, const NavMesh2DClient::Query& query) = 0;
    [[nodiscard]] virtual std::uint32_t addObstacle(const NavMesh2DClient::Obstacle& obstacle) = 0;
    virtual void setObstacle(std::uint32_t id, const NavMesh2DClient::Obstacle& obstacle) = 0;
    [[nodiscard]] virtual bool removeObstacle(std::uint32_t id) = 0;
    [[nodiscard]] virtual NavMesh2DClient::FoundObstacle getObstacle(std::uint32_t id) = 0;
    [[nodiscard]] virtual std::uint32_t addLink(const Link2D& link) = 0;
    [[nodiscard]] virtual bool removeLink(std::uint32_t id) = 0;
    [[nodiscard]] virtual NavMesh2DClient::FoundLink getLink(std::uint32_t id) = 0;
    virtual void rebuild(const NavGeometry2D& geometry, haylen::math::Rect2D area) = 0;
    virtual void update() = 0;
    virtual void whenUpToDate(HaylenCallback done) noexcept = 0;
    virtual void readTriangles(HaylenSink triangles) noexcept = 0;
    virtual void drawDebug(haylen::debug::DebugDrawClient target) noexcept = 0;
    [[nodiscard]] virtual Crowd2DClient createCrowd(const Crowd2DClient::Options& options) = 0;
    virtual void release() noexcept = 0;

  protected:
    NavMesh2DProvider() = default;

  private:
    static HaylenResult encodeEntry(void* self, HaylenSink pieces, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<NavMesh2DProvider*>(self)->encode(pieces); });
    }

    static void getFactsEntry(void* self, HaylenNavigation2DNavMesh2DFacts* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = NavMesh2DClient::Facts::toC(static_cast<NavMesh2DProvider*>(self)->getFacts()); });
    }

    static void readAreasEntry(void* self, HaylenSink areas) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<NavMesh2DProvider*>(self)->readAreas(areas); });
    }

    static void getCountsEntry(void* self, HaylenNavigation2DNavMesh2DCounts* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NavMesh2DClient::kName, "getCounts", {}}, [&]() noexcept { *result = NavMesh2DClient::Counts::toC(static_cast<NavMesh2DProvider*>(self)->getCounts()); });
    }

    static HaylenResult findNearestEntry(void* self, HaylenVec2 point, const HaylenNavigation2DNavMesh2DQuery* query, HaylenNavigation2DNavMesh2DLocation* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh2DClient::kName, "findNearest", {{query == nullptr ? nullptr : &query->header, HAYLEN_NAVIGATION2D_NAV_MESH2D_QUERY_TYPE, "haylen.navigation2d.NavMesh2D.Query"}}}, [&] {
            haylen::core::ContractChain::requireKnown(query->header.next, static_cast<NavMesh2DProvider*>(self)->getKnownChains(), NavMesh2DClient::kName, "findNearest");
            *result = NavMesh2DClient::Location::toC(static_cast<NavMesh2DProvider*>(self)->findNearest(haylen::core::ContractValues::fromC(point), NavMesh2DClient::Query::fromC(*query)));
        });
        // clang-format on
    }

    static HaylenResult findPathEntry(void* self, HaylenVec2 start, HaylenVec2 goal, const HaylenNavigation2DNavMesh2DQuery* query, HaylenSink points, HaylenNavigation2DNavMesh2DPathFacts* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh2DClient::kName, "findPath", {{query == nullptr ? nullptr : &query->header, HAYLEN_NAVIGATION2D_NAV_MESH2D_QUERY_TYPE, "haylen.navigation2d.NavMesh2D.Query"}}}, [&] {
            haylen::core::ContractChain::requireKnown(query->header.next, static_cast<NavMesh2DProvider*>(self)->getKnownChains(), NavMesh2DClient::kName, "findPath");
            *result = NavMesh2DClient::PathFacts::toC(static_cast<NavMesh2DProvider*>(self)->findPath(haylen::core::ContractValues::fromC(start), haylen::core::ContractValues::fromC(goal), NavMesh2DClient::Query::fromC(*query), points));
        });
        // clang-format on
    }

    static HaylenResult raycastEntry(void* self, HaylenVec2 start, HaylenVec2 end, const HaylenNavigation2DNavMesh2DQuery* query, HaylenNavigation2DNavMesh2DHit* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh2DClient::kName, "raycast", {{query == nullptr ? nullptr : &query->header, HAYLEN_NAVIGATION2D_NAV_MESH2D_QUERY_TYPE, "haylen.navigation2d.NavMesh2D.Query"}}}, [&] {
            haylen::core::ContractChain::requireKnown(query->header.next, static_cast<NavMesh2DProvider*>(self)->getKnownChains(), NavMesh2DClient::kName, "raycast");
            *result = NavMesh2DClient::Hit::toC(static_cast<NavMesh2DProvider*>(self)->raycast(haylen::core::ContractValues::fromC(start), haylen::core::ContractValues::fromC(end), NavMesh2DClient::Query::fromC(*query)));
        });
        // clang-format on
    }

    static HaylenResult moveAlongSurfaceEntry(void* self, HaylenVec2 start, HaylenVec2 end, const HaylenNavigation2DNavMesh2DQuery* query, HaylenNavigation2DNavMesh2DLocation* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh2DClient::kName, "moveAlongSurface", {{query == nullptr ? nullptr : &query->header, HAYLEN_NAVIGATION2D_NAV_MESH2D_QUERY_TYPE, "haylen.navigation2d.NavMesh2D.Query"}}}, [&] {
            haylen::core::ContractChain::requireKnown(query->header.next, static_cast<NavMesh2DProvider*>(self)->getKnownChains(), NavMesh2DClient::kName, "moveAlongSurface");
            *result = NavMesh2DClient::Location::toC(static_cast<NavMesh2DProvider*>(self)->moveAlongSurface(haylen::core::ContractValues::fromC(start), haylen::core::ContractValues::fromC(end), NavMesh2DClient::Query::fromC(*query)));
        });
        // clang-format on
    }

    static HaylenResult findDistanceToWallEntry(void* self, HaylenVec2 point, float radius, const HaylenNavigation2DNavMesh2DQuery* query, HaylenNavigation2DNavMesh2DWallHit* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh2DClient::kName, "findDistanceToWall", {{query == nullptr ? nullptr : &query->header, HAYLEN_NAVIGATION2D_NAV_MESH2D_QUERY_TYPE, "haylen.navigation2d.NavMesh2D.Query"}}}, [&] {
            haylen::core::ContractChain::requireKnown(query->header.next, static_cast<NavMesh2DProvider*>(self)->getKnownChains(), NavMesh2DClient::kName, "findDistanceToWall");
            *result = NavMesh2DClient::WallHit::toC(static_cast<NavMesh2DProvider*>(self)->findDistanceToWall(haylen::core::ContractValues::fromC(point), radius, NavMesh2DClient::Query::fromC(*query)));
        });
        // clang-format on
    }

    static HaylenResult findRandomPointEntry(void* self, uint64_t seed, const HaylenNavigation2DNavMesh2DQuery* query, HaylenNavigation2DNavMesh2DLocation* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh2DClient::kName, "findRandomPoint", {{query == nullptr ? nullptr : &query->header, HAYLEN_NAVIGATION2D_NAV_MESH2D_QUERY_TYPE, "haylen.navigation2d.NavMesh2D.Query"}}}, [&] {
            haylen::core::ContractChain::requireKnown(query->header.next, static_cast<NavMesh2DProvider*>(self)->getKnownChains(), NavMesh2DClient::kName, "findRandomPoint");
            *result = NavMesh2DClient::Location::toC(static_cast<NavMesh2DProvider*>(self)->findRandomPoint(seed, NavMesh2DClient::Query::fromC(*query)));
        });
        // clang-format on
    }

    static HaylenResult findRandomPointAroundEntry(void* self, HaylenVec2 center, float radius, uint64_t seed, const HaylenNavigation2DNavMesh2DQuery* query, HaylenNavigation2DNavMesh2DLocation* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh2DClient::kName, "findRandomPointAround", {{query == nullptr ? nullptr : &query->header, HAYLEN_NAVIGATION2D_NAV_MESH2D_QUERY_TYPE, "haylen.navigation2d.NavMesh2D.Query"}}}, [&] {
            haylen::core::ContractChain::requireKnown(query->header.next, static_cast<NavMesh2DProvider*>(self)->getKnownChains(), NavMesh2DClient::kName, "findRandomPointAround");
            *result = NavMesh2DClient::Location::toC(static_cast<NavMesh2DProvider*>(self)->findRandomPointAround(haylen::core::ContractValues::fromC(center), radius, seed, NavMesh2DClient::Query::fromC(*query)));
        });
        // clang-format on
    }

    static HaylenResult addObstacleEntry(void* self, const HaylenNavigation2DNavMesh2DObstacle* obstacle, uint32_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh2DClient::kName, "addObstacle", {{obstacle == nullptr ? nullptr : &obstacle->header, HAYLEN_NAVIGATION2D_NAV_MESH2D_OBSTACLE_TYPE, "haylen.navigation2d.NavMesh2D.Obstacle"}}}, [&] {
            haylen::core::ContractChain::requireKnown(obstacle->header.next, static_cast<NavMesh2DProvider*>(self)->getKnownChains(), NavMesh2DClient::kName, "addObstacle");
            *result = static_cast<NavMesh2DProvider*>(self)->addObstacle(NavMesh2DClient::Obstacle::fromC(*obstacle));
        });
        // clang-format on
    }

    static HaylenResult setObstacleEntry(void* self, uint32_t id, const HaylenNavigation2DNavMesh2DObstacle* obstacle, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh2DClient::kName, "setObstacle", {{obstacle == nullptr ? nullptr : &obstacle->header, HAYLEN_NAVIGATION2D_NAV_MESH2D_OBSTACLE_TYPE, "haylen.navigation2d.NavMesh2D.Obstacle"}}}, [&] {
            haylen::core::ContractChain::requireKnown(obstacle->header.next, static_cast<NavMesh2DProvider*>(self)->getKnownChains(), NavMesh2DClient::kName, "setObstacle");
            static_cast<NavMesh2DProvider*>(self)->setObstacle(id, NavMesh2DClient::Obstacle::fromC(*obstacle));
        });
        // clang-format on
    }

    static HaylenResult removeObstacleEntry(void* self, uint32_t id, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh2DClient::kName, "removeObstacle", {}}, [&] { *result = static_cast<NavMesh2DProvider*>(self)->removeObstacle(id); });
    }

    static HaylenResult getObstacleEntry(void* self, uint32_t id, HaylenNavigation2DNavMesh2DFoundObstacle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh2DClient::kName, "getObstacle", {}}, [&] { *result = NavMesh2DClient::FoundObstacle::toC(static_cast<NavMesh2DProvider*>(self)->getObstacle(id)); });
    }

    static HaylenResult addLinkEntry(void* self, const HaylenNavigation2DLink2D* link, uint32_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh2DClient::kName, "addLink", {{link == nullptr ? nullptr : &link->header, HAYLEN_NAVIGATION2D_LINK2D_TYPE, "haylen.navigation2d.Link2D"}}}, [&] {
            haylen::core::ContractChain::requireKnown(link->header.next, static_cast<NavMesh2DProvider*>(self)->getKnownChains(), NavMesh2DClient::kName, "addLink");
            *result = static_cast<NavMesh2DProvider*>(self)->addLink(Link2D::fromC(*link));
        });
        // clang-format on
    }

    static HaylenResult removeLinkEntry(void* self, uint32_t id, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh2DClient::kName, "removeLink", {}}, [&] { *result = static_cast<NavMesh2DProvider*>(self)->removeLink(id); });
    }

    static HaylenResult getLinkEntry(void* self, uint32_t id, HaylenNavigation2DNavMesh2DFoundLink* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh2DClient::kName, "getLink", {}}, [&] { *result = NavMesh2DClient::FoundLink::toC(static_cast<NavMesh2DProvider*>(self)->getLink(id)); });
    }

    static HaylenResult rebuildEntry(void* self, const HaylenNavigation2DNavGeometry2D* geometry, HaylenRect area, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh2DClient::kName, "rebuild", {{geometry == nullptr ? nullptr : &geometry->header, HAYLEN_NAVIGATION2D_NAV_GEOMETRY2D_TYPE, "haylen.navigation2d.NavGeometry2D"}}}, [&] {
            haylen::core::ContractChain::requireKnown(geometry->header.next, static_cast<NavMesh2DProvider*>(self)->getKnownChains(), NavMesh2DClient::kName, "rebuild");
            static_cast<NavMesh2DProvider*>(self)->rebuild(NavGeometry2D::fromC(*geometry), haylen::core::ContractValues::fromC(area));
        });
        // clang-format on
    }

    static HaylenResult updateEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh2DClient::kName, "update", {}}, [&] { static_cast<NavMesh2DProvider*>(self)->update(); });
    }

    static void whenUpToDateEntry(void* self, HaylenCallback done) noexcept {
        // clang-format off
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NavMesh2DClient::kName, "whenUpToDate", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(done);
        }, [&](auto& handed) noexcept -> void {
            handed.pass();
            static_cast<NavMesh2DProvider*>(self)->whenUpToDate(done);
        });
        // clang-format on
    }

    static void readTrianglesEntry(void* self, HaylenSink triangles) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NavMesh2DClient::kName, "readTriangles", {}}, [&]() noexcept { static_cast<NavMesh2DProvider*>(self)->readTriangles(triangles); });
    }

    static void drawDebugEntry(void* self, HaylenObject target) noexcept {
        // clang-format off
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NavMesh2DClient::kName, "drawDebug", {}}, [&]() noexcept -> void {
            if (!haylen::core::ContractArguments::admit(target, NavMesh2DClient::kName, "drawDebug", "target")) {
                return;
            }
            static_cast<NavMesh2DProvider*>(self)->drawDebug(haylen::debug::DebugDrawClient(target));
        });
        // clang-format on
    }

    static HaylenResult createCrowdEntry(void* self, const HaylenNavigation2DCrowd2DOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh2DClient::kName, "createCrowd", {{options == nullptr ? nullptr : &options->header, HAYLEN_NAVIGATION2D_CROWD2D_OPTIONS_TYPE, "haylen.navigation2d.Crowd2D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<NavMesh2DProvider*>(self)->getKnownChains(), NavMesh2DClient::kName, "createCrowd");
            *result = static_cast<NavMesh2DProvider*>(self)->createCrowd(Crowd2DClient::Options::fromC(*options)).getObject();
        });
        // clang-format on
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NavMesh2DClient::kName, "release", {}}, [&]() noexcept { static_cast<NavMesh2DProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenNavigation2DNavMesh2DTable& getTable() noexcept {
        static constexpr HaylenNavigation2DNavMesh2DTable table{.encode = &NavMesh2DProvider::encodeEntry, .getFacts = &NavMesh2DProvider::getFactsEntry, .readAreas = &NavMesh2DProvider::readAreasEntry, .getCounts = &NavMesh2DProvider::getCountsEntry, .findNearest = &NavMesh2DProvider::findNearestEntry, .findPath = &NavMesh2DProvider::findPathEntry, .raycast = &NavMesh2DProvider::raycastEntry, .moveAlongSurface = &NavMesh2DProvider::moveAlongSurfaceEntry, .findDistanceToWall = &NavMesh2DProvider::findDistanceToWallEntry, .findRandomPoint = &NavMesh2DProvider::findRandomPointEntry, .findRandomPointAround = &NavMesh2DProvider::findRandomPointAroundEntry, .addObstacle = &NavMesh2DProvider::addObstacleEntry, .setObstacle = &NavMesh2DProvider::setObstacleEntry, .removeObstacle = &NavMesh2DProvider::removeObstacleEntry, .getObstacle = &NavMesh2DProvider::getObstacleEntry, .addLink = &NavMesh2DProvider::addLinkEntry, .removeLink = &NavMesh2DProvider::removeLinkEntry, .getLink = &NavMesh2DProvider::getLinkEntry, .rebuild = &NavMesh2DProvider::rebuildEntry, .update = &NavMesh2DProvider::updateEntry, .whenUpToDate = &NavMesh2DProvider::whenUpToDateEntry, .readTriangles = &NavMesh2DProvider::readTrianglesEntry, .drawDebug = &NavMesh2DProvider::drawDebugEntry, .createCrowd = &NavMesh2DProvider::createCrowdEntry, .release = &NavMesh2DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::navigation2d
