// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `8ae2013771cbf66b9b6d40d41272b06c8b0659a8dc5443a3cf1affb03baa8eb0`.
#pragma once

#include <cstdint>
#include <span>
#include <type_traits>

#include "haylen/3d/navigation/Crowd3DClient.hpp"
#include "haylen/3d/navigation/Link3D.hpp"
#include "haylen/3d/navigation/NavGeometry3D.hpp"
#include "haylen/3d/navigation/NavMesh3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::navigation3d {

// The base of an implementation of `haylen.navigation3d.NavMesh3D`, whose object fills the table of the contract with the functions of the class.
class NavMesh3DProvider {
  public:
    virtual ~NavMesh3DProvider() = default;

    NavMesh3DProvider(const NavMesh3DProvider&) = delete;
    NavMesh3DProvider& operator=(const NavMesh3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {table, this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] NavMesh3DClient getClient() noexcept {
        return NavMesh3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static NavMesh3DProvider* findProvider(HaylenObject object) noexcept {
        return isOwn(object) ? static_cast<NavMesh3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void encode(HaylenSink /*pieces*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend reads and writes no files of meshes.");
    }
    [[nodiscard]] virtual NavMesh3DClient::Facts getFacts() noexcept = 0;
    virtual void readAreas(HaylenSink areas) noexcept = 0;
    [[nodiscard]] virtual NavMesh3DClient::Counts getCounts() noexcept = 0;
    [[nodiscard]] virtual NavMesh3DClient::Location findNearest(haylen::math::Vec3 point, const NavMesh3DClient::Query& query) = 0;
    [[nodiscard]] virtual NavMesh3DClient::PathFacts findPath(haylen::math::Vec3 start, haylen::math::Vec3 goal, const NavMesh3DClient::Query& query, HaylenSink points) = 0;
    [[nodiscard]] virtual NavMesh3DClient::Hit raycast(haylen::math::Vec3 /*start*/, haylen::math::Vec3 /*end*/, const NavMesh3DClient::Query& /*query*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend finds no walls.");
    }
    [[nodiscard]] virtual NavMesh3DClient::Location moveAlongSurface(haylen::math::Vec3 /*start*/, haylen::math::Vec3 /*end*/, const NavMesh3DClient::Query& /*query*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend finds no walls.");
    }
    [[nodiscard]] virtual NavMesh3DClient::WallHit findDistanceToWall(haylen::math::Vec3 /*point*/, float /*radius*/, const NavMesh3DClient::Query& /*query*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend finds no walls.");
    }
    [[nodiscard]] virtual NavMesh3DClient::Location findRandomPoint(std::uint64_t /*seed*/, const NavMesh3DClient::Query& /*query*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend picks no random points.");
    }
    [[nodiscard]] virtual NavMesh3DClient::Location findRandomPointAround(haylen::math::Vec3 /*center*/, float /*radius*/, std::uint64_t /*seed*/, const NavMesh3DClient::Query& /*query*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend picks no random points.");
    }
    [[nodiscard]] virtual std::uint32_t addObstacle(const NavMesh3DClient::Obstacle& /*obstacle*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend carves no obstacles into its meshes.");
    }
    virtual void setObstacle(std::uint32_t /*id*/, const NavMesh3DClient::Obstacle& /*obstacle*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend carves no obstacles into its meshes.");
    }
    [[nodiscard]] virtual bool removeObstacle(std::uint32_t /*id*/) {
        return false;
    }
    [[nodiscard]] virtual NavMesh3DClient::FoundObstacle getObstacle(std::uint32_t /*id*/) {
        return {};
    }
    [[nodiscard]] virtual std::uint32_t addLink(const Link3D& /*link*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend crosses no links.");
    }
    [[nodiscard]] virtual bool removeLink(std::uint32_t /*id*/) {
        return false;
    }
    [[nodiscard]] virtual NavMesh3DClient::FoundLink getLink(std::uint32_t /*id*/) {
        return {};
    }
    virtual void rebuild(const NavGeometry3D& /*geometry*/, haylen::math::Box3D /*area*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend builds no part of a mesh again.");
    }
    virtual void update() {}
    virtual void whenUpToDate(HaylenCallback done) noexcept {
        haylen::core::ContractArguments::release(done);
    }
    virtual void readTriangles(HaylenSink /*triangles*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend gives no triangles of its meshes.");
    }
    virtual void drawDebug(haylen::debug::DebugDrawClient /*target*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend draws no debug view.");
    }
    [[nodiscard]] virtual Crowd3DClient createCrowd(const Crowd3DClient::Options& /*options*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend moves no crowds.");
    }
    virtual void release() noexcept = 0;

  protected:
    // Takes `this` of the final class that implements the interface, whose table leaves out every function that may be left out and that the class does not override.
    template <typename Implementation> explicit NavMesh3DProvider(const Implementation* /*implementation*/) noexcept : table(&getTable<Implementation>()) {}

  private:
    static HaylenResult encodeEntry(void* self, HaylenSink pieces, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<NavMesh3DProvider*>(self)->encode(pieces); });
    }

    static void getFactsEntry(void* self, HaylenNavigation3DNavMesh3DFacts* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = NavMesh3DClient::Facts::toC(static_cast<NavMesh3DProvider*>(self)->getFacts()); });
    }

    static void readAreasEntry(void* self, HaylenSink areas) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<NavMesh3DProvider*>(self)->readAreas(areas); });
    }

    static void getCountsEntry(void* self, HaylenNavigation3DNavMesh3DCounts* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NavMesh3DClient::kName, "getCounts", {}}, [&]() noexcept { *result = NavMesh3DClient::Counts::toC(static_cast<NavMesh3DProvider*>(self)->getCounts()); });
    }

    static HaylenResult findNearestEntry(void* self, HaylenVec3 point, const HaylenNavigation3DNavMesh3DQuery* query, HaylenNavigation3DNavMesh3DLocation* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh3DClient::kName, "findNearest", {{query == nullptr ? nullptr : &query->header, HAYLEN_NAVIGATION3D_NAV_MESH3D_QUERY_TYPE, "haylen.navigation3d.NavMesh3D.Query"}}}, [&] {
            haylen::core::ContractChain::requireKnown(query->header.next, static_cast<NavMesh3DProvider*>(self)->getKnownChains(), NavMesh3DClient::kName, "findNearest");
            *result = NavMesh3DClient::Location::toC(static_cast<NavMesh3DProvider*>(self)->findNearest(haylen::core::ContractValues::fromC(point), NavMesh3DClient::Query::fromC(*query)));
        });
        // clang-format on
    }

    static HaylenResult findPathEntry(void* self, HaylenVec3 start, HaylenVec3 goal, const HaylenNavigation3DNavMesh3DQuery* query, HaylenSink points, HaylenNavigation3DNavMesh3DPathFacts* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh3DClient::kName, "findPath", {{query == nullptr ? nullptr : &query->header, HAYLEN_NAVIGATION3D_NAV_MESH3D_QUERY_TYPE, "haylen.navigation3d.NavMesh3D.Query"}}}, [&] {
            haylen::core::ContractChain::requireKnown(query->header.next, static_cast<NavMesh3DProvider*>(self)->getKnownChains(), NavMesh3DClient::kName, "findPath");
            *result = NavMesh3DClient::PathFacts::toC(static_cast<NavMesh3DProvider*>(self)->findPath(haylen::core::ContractValues::fromC(start), haylen::core::ContractValues::fromC(goal), NavMesh3DClient::Query::fromC(*query), points));
        });
        // clang-format on
    }

    static HaylenResult raycastEntry(void* self, HaylenVec3 start, HaylenVec3 end, const HaylenNavigation3DNavMesh3DQuery* query, HaylenNavigation3DNavMesh3DHit* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh3DClient::kName, "raycast", {{query == nullptr ? nullptr : &query->header, HAYLEN_NAVIGATION3D_NAV_MESH3D_QUERY_TYPE, "haylen.navigation3d.NavMesh3D.Query"}}}, [&] {
            haylen::core::ContractChain::requireKnown(query->header.next, static_cast<NavMesh3DProvider*>(self)->getKnownChains(), NavMesh3DClient::kName, "raycast");
            *result = NavMesh3DClient::Hit::toC(static_cast<NavMesh3DProvider*>(self)->raycast(haylen::core::ContractValues::fromC(start), haylen::core::ContractValues::fromC(end), NavMesh3DClient::Query::fromC(*query)));
        });
        // clang-format on
    }

    static HaylenResult moveAlongSurfaceEntry(void* self, HaylenVec3 start, HaylenVec3 end, const HaylenNavigation3DNavMesh3DQuery* query, HaylenNavigation3DNavMesh3DLocation* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh3DClient::kName, "moveAlongSurface", {{query == nullptr ? nullptr : &query->header, HAYLEN_NAVIGATION3D_NAV_MESH3D_QUERY_TYPE, "haylen.navigation3d.NavMesh3D.Query"}}}, [&] {
            haylen::core::ContractChain::requireKnown(query->header.next, static_cast<NavMesh3DProvider*>(self)->getKnownChains(), NavMesh3DClient::kName, "moveAlongSurface");
            *result = NavMesh3DClient::Location::toC(static_cast<NavMesh3DProvider*>(self)->moveAlongSurface(haylen::core::ContractValues::fromC(start), haylen::core::ContractValues::fromC(end), NavMesh3DClient::Query::fromC(*query)));
        });
        // clang-format on
    }

    static HaylenResult findDistanceToWallEntry(void* self, HaylenVec3 point, float radius, const HaylenNavigation3DNavMesh3DQuery* query, HaylenNavigation3DNavMesh3DWallHit* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh3DClient::kName, "findDistanceToWall", {{query == nullptr ? nullptr : &query->header, HAYLEN_NAVIGATION3D_NAV_MESH3D_QUERY_TYPE, "haylen.navigation3d.NavMesh3D.Query"}}}, [&] {
            haylen::core::ContractChain::requireKnown(query->header.next, static_cast<NavMesh3DProvider*>(self)->getKnownChains(), NavMesh3DClient::kName, "findDistanceToWall");
            *result = NavMesh3DClient::WallHit::toC(static_cast<NavMesh3DProvider*>(self)->findDistanceToWall(haylen::core::ContractValues::fromC(point), radius, NavMesh3DClient::Query::fromC(*query)));
        });
        // clang-format on
    }

    static HaylenResult findRandomPointEntry(void* self, uint64_t seed, const HaylenNavigation3DNavMesh3DQuery* query, HaylenNavigation3DNavMesh3DLocation* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh3DClient::kName, "findRandomPoint", {{query == nullptr ? nullptr : &query->header, HAYLEN_NAVIGATION3D_NAV_MESH3D_QUERY_TYPE, "haylen.navigation3d.NavMesh3D.Query"}}}, [&] {
            haylen::core::ContractChain::requireKnown(query->header.next, static_cast<NavMesh3DProvider*>(self)->getKnownChains(), NavMesh3DClient::kName, "findRandomPoint");
            *result = NavMesh3DClient::Location::toC(static_cast<NavMesh3DProvider*>(self)->findRandomPoint(seed, NavMesh3DClient::Query::fromC(*query)));
        });
        // clang-format on
    }

    static HaylenResult findRandomPointAroundEntry(void* self, HaylenVec3 center, float radius, uint64_t seed, const HaylenNavigation3DNavMesh3DQuery* query, HaylenNavigation3DNavMesh3DLocation* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh3DClient::kName, "findRandomPointAround", {{query == nullptr ? nullptr : &query->header, HAYLEN_NAVIGATION3D_NAV_MESH3D_QUERY_TYPE, "haylen.navigation3d.NavMesh3D.Query"}}}, [&] {
            haylen::core::ContractChain::requireKnown(query->header.next, static_cast<NavMesh3DProvider*>(self)->getKnownChains(), NavMesh3DClient::kName, "findRandomPointAround");
            *result = NavMesh3DClient::Location::toC(static_cast<NavMesh3DProvider*>(self)->findRandomPointAround(haylen::core::ContractValues::fromC(center), radius, seed, NavMesh3DClient::Query::fromC(*query)));
        });
        // clang-format on
    }

    static HaylenResult addObstacleEntry(void* self, const HaylenNavigation3DNavMesh3DObstacle* obstacle, uint32_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh3DClient::kName, "addObstacle", {{obstacle == nullptr ? nullptr : &obstacle->header, HAYLEN_NAVIGATION3D_NAV_MESH3D_OBSTACLE_TYPE, "haylen.navigation3d.NavMesh3D.Obstacle"}}}, [&] {
            haylen::core::ContractChain::requireKnown(obstacle->header.next, static_cast<NavMesh3DProvider*>(self)->getKnownChains(), NavMesh3DClient::kName, "addObstacle");
            *result = static_cast<NavMesh3DProvider*>(self)->addObstacle(NavMesh3DClient::Obstacle::fromC(*obstacle));
        });
        // clang-format on
    }

    static HaylenResult setObstacleEntry(void* self, uint32_t id, const HaylenNavigation3DNavMesh3DObstacle* obstacle, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh3DClient::kName, "setObstacle", {{obstacle == nullptr ? nullptr : &obstacle->header, HAYLEN_NAVIGATION3D_NAV_MESH3D_OBSTACLE_TYPE, "haylen.navigation3d.NavMesh3D.Obstacle"}}}, [&] {
            haylen::core::ContractChain::requireKnown(obstacle->header.next, static_cast<NavMesh3DProvider*>(self)->getKnownChains(), NavMesh3DClient::kName, "setObstacle");
            static_cast<NavMesh3DProvider*>(self)->setObstacle(id, NavMesh3DClient::Obstacle::fromC(*obstacle));
        });
        // clang-format on
    }

    static HaylenResult removeObstacleEntry(void* self, uint32_t id, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh3DClient::kName, "removeObstacle", {}}, [&] { *result = static_cast<NavMesh3DProvider*>(self)->removeObstacle(id); });
    }

    static HaylenResult getObstacleEntry(void* self, uint32_t id, HaylenNavigation3DNavMesh3DFoundObstacle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh3DClient::kName, "getObstacle", {}}, [&] { *result = NavMesh3DClient::FoundObstacle::toC(static_cast<NavMesh3DProvider*>(self)->getObstacle(id)); });
    }

    static HaylenResult addLinkEntry(void* self, const HaylenNavigation3DLink3D* link, uint32_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh3DClient::kName, "addLink", {{link == nullptr ? nullptr : &link->header, HAYLEN_NAVIGATION3D_LINK3D_TYPE, "haylen.navigation3d.Link3D"}}}, [&] {
            haylen::core::ContractChain::requireKnown(link->header.next, static_cast<NavMesh3DProvider*>(self)->getKnownChains(), NavMesh3DClient::kName, "addLink");
            *result = static_cast<NavMesh3DProvider*>(self)->addLink(Link3D::fromC(*link));
        });
        // clang-format on
    }

    static HaylenResult removeLinkEntry(void* self, uint32_t id, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh3DClient::kName, "removeLink", {}}, [&] { *result = static_cast<NavMesh3DProvider*>(self)->removeLink(id); });
    }

    static HaylenResult getLinkEntry(void* self, uint32_t id, HaylenNavigation3DNavMesh3DFoundLink* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh3DClient::kName, "getLink", {}}, [&] { *result = NavMesh3DClient::FoundLink::toC(static_cast<NavMesh3DProvider*>(self)->getLink(id)); });
    }

    static HaylenResult rebuildEntry(void* self, const HaylenNavigation3DNavGeometry3D* geometry, HaylenBox3D area, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh3DClient::kName, "rebuild", {{geometry == nullptr ? nullptr : &geometry->header, HAYLEN_NAVIGATION3D_NAV_GEOMETRY3D_TYPE, "haylen.navigation3d.NavGeometry3D"}}}, [&] {
            haylen::core::ContractChain::requireKnown(geometry->header.next, static_cast<NavMesh3DProvider*>(self)->getKnownChains(), NavMesh3DClient::kName, "rebuild");
            static_cast<NavMesh3DProvider*>(self)->rebuild(NavGeometry3D::fromC(*geometry), haylen::core::ContractValues::fromC(area));
        });
        // clang-format on
    }

    static HaylenResult updateEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh3DClient::kName, "update", {}}, [&] { static_cast<NavMesh3DProvider*>(self)->update(); });
    }

    static void whenUpToDateEntry(void* self, HaylenCallback done) noexcept {
        // clang-format off
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NavMesh3DClient::kName, "whenUpToDate", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(done);
        }, [&](auto& handed) noexcept -> void {
            handed.pass();
            static_cast<NavMesh3DProvider*>(self)->whenUpToDate(done);
        });
        // clang-format on
    }

    static HaylenResult readTrianglesEntry(void* self, HaylenSink triangles, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh3DClient::kName, "readTriangles", {}}, [&] { static_cast<NavMesh3DProvider*>(self)->readTriangles(triangles); });
    }

    static HaylenResult drawDebugEntry(void* self, HaylenObject target, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh3DClient::kName, "drawDebug", {}}, [&] {
            haylen::core::ContractArguments::require(target, NavMesh3DClient::kName, "drawDebug", "target");
            static_cast<NavMesh3DProvider*>(self)->drawDebug(haylen::debug::DebugDrawClient(target));
        });
        // clang-format on
    }

    static HaylenResult createCrowdEntry(void* self, const HaylenNavigation3DCrowd3DOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavMesh3DClient::kName, "createCrowd", {{options == nullptr ? nullptr : &options->header, HAYLEN_NAVIGATION3D_CROWD3D_OPTIONS_TYPE, "haylen.navigation3d.Crowd3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<NavMesh3DProvider*>(self)->getKnownChains(), NavMesh3DClient::kName, "createCrowd");
            *result = static_cast<NavMesh3DProvider*>(self)->createCrowd(Crowd3DClient::Options::fromC(*options)).getObject();
        });
        // clang-format on
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NavMesh3DClient::kName, "release", {}}, [&]() noexcept { static_cast<NavMesh3DProvider*>(self)->release(); });
    }

    // The table of every class holds the same required functions, by which the provider knows its own objects.
    [[nodiscard]] static bool isOwn(HaylenObject object) noexcept {
        return object.table != nullptr && static_cast<const HaylenNavigation3DNavMesh3DTable*>(object.table)->getFacts == &NavMesh3DProvider::getFactsEntry;
    }

    template <typename Implementation> [[nodiscard]] static constexpr HaylenNavigation3DNavMesh3DTable makeTable() noexcept {
        HaylenNavigation3DNavMesh3DTable made{.encode = &NavMesh3DProvider::encodeEntry, .getFacts = &NavMesh3DProvider::getFactsEntry, .readAreas = &NavMesh3DProvider::readAreasEntry, .getCounts = &NavMesh3DProvider::getCountsEntry, .findNearest = &NavMesh3DProvider::findNearestEntry, .findPath = &NavMesh3DProvider::findPathEntry, .raycast = &NavMesh3DProvider::raycastEntry, .moveAlongSurface = &NavMesh3DProvider::moveAlongSurfaceEntry, .findDistanceToWall = &NavMesh3DProvider::findDistanceToWallEntry, .findRandomPoint = &NavMesh3DProvider::findRandomPointEntry, .findRandomPointAround = &NavMesh3DProvider::findRandomPointAroundEntry, .addObstacle = &NavMesh3DProvider::addObstacleEntry, .setObstacle = &NavMesh3DProvider::setObstacleEntry, .removeObstacle = &NavMesh3DProvider::removeObstacleEntry, .getObstacle = &NavMesh3DProvider::getObstacleEntry, .addLink = &NavMesh3DProvider::addLinkEntry, .removeLink = &NavMesh3DProvider::removeLinkEntry, .getLink = &NavMesh3DProvider::getLinkEntry, .rebuild = &NavMesh3DProvider::rebuildEntry, .update = &NavMesh3DProvider::updateEntry, .whenUpToDate = &NavMesh3DProvider::whenUpToDateEntry, .readTriangles = &NavMesh3DProvider::readTrianglesEntry, .drawDebug = &NavMesh3DProvider::drawDebugEntry, .createCrowd = &NavMesh3DProvider::createCrowdEntry, .release = &NavMesh3DProvider::releaseEntry};
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::encode), decltype(&NavMesh3DProvider::encode)>; }) {
            made.encode = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::raycast), decltype(&NavMesh3DProvider::raycast)>; }) {
            made.raycast = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::moveAlongSurface), decltype(&NavMesh3DProvider::moveAlongSurface)>; }) {
            made.moveAlongSurface = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::findDistanceToWall), decltype(&NavMesh3DProvider::findDistanceToWall)>; }) {
            made.findDistanceToWall = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::findRandomPoint), decltype(&NavMesh3DProvider::findRandomPoint)>; }) {
            made.findRandomPoint = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::findRandomPointAround), decltype(&NavMesh3DProvider::findRandomPointAround)>; }) {
            made.findRandomPointAround = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::addObstacle), decltype(&NavMesh3DProvider::addObstacle)>; }) {
            made.addObstacle = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::setObstacle), decltype(&NavMesh3DProvider::setObstacle)>; }) {
            made.setObstacle = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::removeObstacle), decltype(&NavMesh3DProvider::removeObstacle)>; }) {
            made.removeObstacle = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::getObstacle), decltype(&NavMesh3DProvider::getObstacle)>; }) {
            made.getObstacle = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::addLink), decltype(&NavMesh3DProvider::addLink)>; }) {
            made.addLink = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::removeLink), decltype(&NavMesh3DProvider::removeLink)>; }) {
            made.removeLink = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::getLink), decltype(&NavMesh3DProvider::getLink)>; }) {
            made.getLink = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::rebuild), decltype(&NavMesh3DProvider::rebuild)>; }) {
            made.rebuild = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::update), decltype(&NavMesh3DProvider::update)>; }) {
            made.update = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::whenUpToDate), decltype(&NavMesh3DProvider::whenUpToDate)>; }) {
            made.whenUpToDate = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::readTriangles), decltype(&NavMesh3DProvider::readTriangles)>; }) {
            made.readTriangles = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::drawDebug), decltype(&NavMesh3DProvider::drawDebug)>; }) {
            made.drawDebug = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::createCrowd), decltype(&NavMesh3DProvider::createCrowd)>; }) {
            made.createCrowd = nullptr;
        }
        return made;
    }

    template <typename Implementation> [[nodiscard]] static const HaylenNavigation3DNavMesh3DTable& getTable() noexcept {
        static constexpr HaylenNavigation3DNavMesh3DTable made = makeTable<Implementation>();
        return made;
    }

    const HaylenNavigation3DNavMesh3DTable* table;
};

} // namespace haylen::navigation3d
