// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `0cb36dd643d5dfafcd2eef7e8cc03cf3eed91c17b1ee24f49f73b57dd5ae200a`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "haylen/2d/navigation/AreaCosts2D.hpp"
#include "haylen/2d/navigation/BakeSettings2D.hpp"
#include "haylen/2d/navigation/Crowd2DClient.hpp"
#include "haylen/2d/navigation/Link2D.hpp"
#include "haylen/2d/navigation/NavGeometry2D.hpp"
#include "haylen/2d/navigation/NavigationCapabilities2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNavigation2D.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractCapabilities.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::navigation2d {

// The client of the interface `haylen.navigation2d.NavMesh2D`, which calls the table of its provider. The part of a navigation mesh that its backend holds: its triangles, links and obstacles, the queries over them and the rebuilds of its tiles. The engine checks every value before it reaches the mesh and calls it on the frame thread, except `encode`, `getFacts` and `readAreas`, which may run on any thread while nothing changes the mesh, and `release`. A mesh of the engine that a plugin calls checks every value as the meshes of scripts do and fails with `invalid` for one out of its range. Every function that belongs to a capability is there exactly when the backend names the capability in `getCapabilities`.
class NavMesh2DClient final {
  public:
    // How a path reaches its goal.
    enum class PathStatus : std::uint32_t {
        Complete,
        Partial,
        Outside,
    };

    // The shape of an obstacle.
    enum class ObstacleShape : std::uint32_t {
        Circle,
        Box,
        Polygon,
    };

    // How a query searches the mesh, which the engine checked.
    struct Query {
        static constexpr std::uint64_t kType = HAYLEN_NAVIGATION2D_NAV_MESH2D_QUERY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.navigation2d.NavMesh2D.Query";

        AreaCosts2D filter{};
        haylen::math::Vec2 searchExtents{};
        std::uint32_t maxNodes{};
        std::uint32_t maxPolygons{};
        std::uint32_t maxPoints{};
        float radius{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNavigation2DNavMesh2DQuery toC(const Query& value) noexcept {
            HaylenNavigation2DNavMesh2DQuery result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.filter = AreaCosts2D::toC(value.filter);
            result.searchExtents = haylen::core::ContractValues::toC(value.searchExtents);
            result.maxNodes = value.maxNodes;
            result.maxPolygons = value.maxPolygons;
            result.maxPoints = value.maxPoints;
            result.radius = value.radius;
            return result;
        }
        [[nodiscard]] static Query fromC(const HaylenNavigation2DNavMesh2DQuery& value) noexcept {
            Query result;
            result.filter = AreaCosts2D::fromC(value.filter);
            result.searchExtents = haylen::core::ContractValues::fromC(value.searchExtents);
            result.maxNodes = value.maxNodes;
            result.maxPolygons = value.maxPolygons;
            result.maxPoints = value.maxPoints;
            result.radius = value.radius;
            result.next = value.header.next;
            return result;
        }
    };

    // A point on the mesh, or no point.
    struct Location {
        static constexpr std::uint64_t kType = HAYLEN_NAVIGATION2D_NAV_MESH2D_LOCATION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.navigation2d.NavMesh2D.Location";

        bool found{};
        haylen::math::Vec2 position{};
        std::uint64_t polygon{};
        std::uint32_t area{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNavigation2DNavMesh2DLocation toC(const Location& value) noexcept {
            HaylenNavigation2DNavMesh2DLocation result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.found = value.found;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.polygon = value.polygon;
            result.area = value.area;
            return result;
        }
        [[nodiscard]] static Location fromC(const HaylenNavigation2DNavMesh2DLocation& value) noexcept {
            Location result;
            result.found = value.found;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.polygon = value.polygon;
            result.area = value.area;
            result.next = value.header.next;
            return result;
        }
    };

    // A point of a path.
    struct PathPoint {
        static constexpr std::uint64_t kType = HAYLEN_NAVIGATION2D_NAV_MESH2D_PATH_POINT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.navigation2d.NavMesh2D.PathPoint";

        haylen::math::Vec2 position{};
        std::uint32_t link{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNavigation2DNavMesh2DPathPoint toC(const PathPoint& value) noexcept {
            HaylenNavigation2DNavMesh2DPathPoint result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.link = value.link;
            return result;
        }
        [[nodiscard]] static PathPoint fromC(const HaylenNavigation2DNavMesh2DPathPoint& value) noexcept {
            PathPoint result;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.link = value.link;
            result.next = value.header.next;
            return result;
        }
    };

    // How a path reaches its goal.
    struct PathFacts {
        static constexpr std::uint64_t kType = HAYLEN_NAVIGATION2D_NAV_MESH2D_PATH_FACTS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.navigation2d.NavMesh2D.PathFacts";

        NavMesh2DClient::PathStatus status{};
        float length{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNavigation2DNavMesh2DPathFacts toC(const PathFacts& value) noexcept {
            HaylenNavigation2DNavMesh2DPathFacts result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.status = static_cast<std::uint32_t>(value.status);
            result.length = value.length;
            return result;
        }
        [[nodiscard]] static PathFacts fromC(const HaylenNavigation2DNavMesh2DPathFacts& value) noexcept {
            PathFacts result;
            result.status = static_cast<NavMesh2DClient::PathStatus>(value.status);
            result.length = value.length;
            result.next = value.header.next;
            return result;
        }
    };

    // Where a ray along the mesh stopped, or no hit when it reached its end.
    struct Hit {
        static constexpr std::uint64_t kType = HAYLEN_NAVIGATION2D_NAV_MESH2D_HIT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.navigation2d.NavMesh2D.Hit";

        bool hit{};
        haylen::math::Vec2 point{};
        haylen::math::Vec2 normal{};
        float distance{};
        float fraction{};
        std::uint64_t polygon{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNavigation2DNavMesh2DHit toC(const Hit& value) noexcept {
            HaylenNavigation2DNavMesh2DHit result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.hit = value.hit;
            result.point = haylen::core::ContractValues::toC(value.point);
            result.normal = haylen::core::ContractValues::toC(value.normal);
            result.distance = value.distance;
            result.fraction = value.fraction;
            result.polygon = value.polygon;
            return result;
        }
        [[nodiscard]] static Hit fromC(const HaylenNavigation2DNavMesh2DHit& value) noexcept {
            Hit result;
            result.hit = value.hit;
            result.point = haylen::core::ContractValues::fromC(value.point);
            result.normal = haylen::core::ContractValues::fromC(value.normal);
            result.distance = value.distance;
            result.fraction = value.fraction;
            result.polygon = value.polygon;
            result.next = value.header.next;
            return result;
        }
    };

    // The closest wall within a radius of a point, or no wall.
    struct WallHit {
        static constexpr std::uint64_t kType = HAYLEN_NAVIGATION2D_NAV_MESH2D_WALL_HIT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.navigation2d.NavMesh2D.WallHit";

        bool found{};
        float distance{};
        haylen::math::Vec2 position{};
        haylen::math::Vec2 normal{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNavigation2DNavMesh2DWallHit toC(const WallHit& value) noexcept {
            HaylenNavigation2DNavMesh2DWallHit result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.found = value.found;
            result.distance = value.distance;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.normal = haylen::core::ContractValues::toC(value.normal);
            return result;
        }
        [[nodiscard]] static WallHit fromC(const HaylenNavigation2DNavMesh2DWallHit& value) noexcept {
            WallHit result;
            result.found = value.found;
            result.distance = value.distance;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.normal = haylen::core::ContractValues::fromC(value.normal);
            result.next = value.header.next;
            return result;
        }
    };

    // An obstacle that carves the mesh, which the engine checked, in the units of the world and radians.
    struct Obstacle {
        static constexpr std::uint64_t kType = HAYLEN_NAVIGATION2D_NAV_MESH2D_OBSTACLE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.navigation2d.NavMesh2D.Obstacle";

        NavMesh2DClient::ObstacleShape shape{};
        haylen::math::Vec2 position{};
        float radius{};
        haylen::math::Vec2 halfExtents{};
        float rotation{};
        std::span<const float> points{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNavigation2DNavMesh2DObstacle toC(const Obstacle& value) noexcept {
            HaylenNavigation2DNavMesh2DObstacle result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.shape = static_cast<std::uint32_t>(value.shape);
            result.position = haylen::core::ContractValues::toC(value.position);
            result.radius = value.radius;
            result.halfExtents = haylen::core::ContractValues::toC(value.halfExtents);
            result.rotation = value.rotation;
            result.points = value.points.data();
            result.pointsCount = value.points.size();
            return result;
        }
        [[nodiscard]] static Obstacle fromC(const HaylenNavigation2DNavMesh2DObstacle& value) noexcept {
            Obstacle result;
            result.shape = static_cast<NavMesh2DClient::ObstacleShape>(value.shape);
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.radius = value.radius;
            result.halfExtents = haylen::core::ContractValues::fromC(value.halfExtents);
            result.rotation = value.rotation;
            result.points = value.pointsCount == 0 ? std::span<const float>() : std::span<const float>(value.points, value.pointsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // An obstacle, or no obstacle.
    struct FoundObstacle {
        static constexpr std::uint64_t kType = HAYLEN_NAVIGATION2D_NAV_MESH2D_FOUND_OBSTACLE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.navigation2d.NavMesh2D.FoundObstacle";

        bool found{};
        NavMesh2DClient::Obstacle obstacle{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNavigation2DNavMesh2DFoundObstacle toC(const FoundObstacle& value) noexcept {
            HaylenNavigation2DNavMesh2DFoundObstacle result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.found = value.found;
            result.obstacle = NavMesh2DClient::Obstacle::toC(value.obstacle);
            return result;
        }
        [[nodiscard]] static FoundObstacle fromC(const HaylenNavigation2DNavMesh2DFoundObstacle& value) noexcept {
            FoundObstacle result;
            result.found = value.found;
            result.obstacle = NavMesh2DClient::Obstacle::fromC(value.obstacle);
            result.next = value.header.next;
            return result;
        }
    };

    // A link, or no link.
    struct FoundLink {
        static constexpr std::uint64_t kType = HAYLEN_NAVIGATION2D_NAV_MESH2D_FOUND_LINK_TYPE;
        static constexpr std::string_view kTypeName = "haylen.navigation2d.NavMesh2D.FoundLink";

        bool found{};
        Link2D link{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNavigation2DNavMesh2DFoundLink toC(const FoundLink& value) noexcept {
            HaylenNavigation2DNavMesh2DFoundLink result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.found = value.found;
            result.link = Link2D::toC(value.link);
            return result;
        }
        [[nodiscard]] static FoundLink fromC(const HaylenNavigation2DNavMesh2DFoundLink& value) noexcept {
            FoundLink result;
            result.found = value.found;
            result.link = Link2D::fromC(value.link);
            result.next = value.header.next;
            return result;
        }
    };

    // How much the mesh holds now.
    struct Counts {
        static constexpr std::uint64_t kType = HAYLEN_NAVIGATION2D_NAV_MESH2D_COUNTS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.navigation2d.NavMesh2D.Counts";

        std::uint32_t polygons{};
        std::uint32_t obstacles{};
        std::uint32_t links{};
        std::uint32_t pendingTiles{};
        bool upToDate{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNavigation2DNavMesh2DCounts toC(const Counts& value) noexcept {
            HaylenNavigation2DNavMesh2DCounts result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.polygons = value.polygons;
            result.obstacles = value.obstacles;
            result.links = value.links;
            result.pendingTiles = value.pendingTiles;
            result.upToDate = value.upToDate;
            return result;
        }
        [[nodiscard]] static Counts fromC(const HaylenNavigation2DNavMesh2DCounts& value) noexcept {
            Counts result;
            result.polygons = value.polygons;
            result.obstacles = value.obstacles;
            result.links = value.links;
            result.pendingTiles = value.pendingTiles;
            result.upToDate = value.upToDate;
            result.next = value.header.next;
            return result;
        }
    };

    // What a mesh keeps from its bake on.
    struct Facts {
        static constexpr std::uint64_t kType = HAYLEN_NAVIGATION2D_NAV_MESH2D_FACTS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.navigation2d.NavMesh2D.Facts";

        BakeSettings2D settings{};
        haylen::math::Rect2D bounds{};
        std::uint32_t tiles{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNavigation2DNavMesh2DFacts toC(const Facts& value) noexcept {
            HaylenNavigation2DNavMesh2DFacts result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.settings = BakeSettings2D::toC(value.settings);
            result.bounds = haylen::core::ContractValues::toC(value.bounds);
            result.tiles = value.tiles;
            return result;
        }
        [[nodiscard]] static Facts fromC(const HaylenNavigation2DNavMesh2DFacts& value) noexcept {
            Facts result;
            result.settings = BakeSettings2D::fromC(value.settings);
            result.bounds = haylen::core::ContractValues::fromC(value.bounds);
            result.tiles = value.tiles;
            result.next = value.header.next;
            return result;
        }
    };

    // The name of an area.
    struct Area {
        static constexpr std::uint64_t kType = HAYLEN_NAVIGATION2D_NAV_MESH2D_AREA_TYPE;
        static constexpr std::string_view kTypeName = "haylen.navigation2d.NavMesh2D.Area";

        std::string_view name{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNavigation2DNavMesh2DArea toC(const Area& value) noexcept {
            HaylenNavigation2DNavMesh2DArea result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            return result;
        }
        [[nodiscard]] static Area fromC(const HaylenNavigation2DNavMesh2DArea& value) noexcept {
            Area result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.next = value.header.next;
            return result;
        }
    };

    // A piece of the bytes of a file.
    struct Piece {
        static constexpr std::uint64_t kType = HAYLEN_NAVIGATION2D_NAV_MESH2D_PIECE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.navigation2d.NavMesh2D.Piece";

        std::span<const std::byte> data{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNavigation2DNavMesh2DPiece toC(const Piece& value) noexcept {
            HaylenNavigation2DNavMesh2DPiece result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.data = haylen::core::ContractValues::toC(value.data);
            return result;
        }
        [[nodiscard]] static Piece fromC(const HaylenNavigation2DNavMesh2DPiece& value) noexcept {
            Piece result;
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.next = value.header.next;
            return result;
        }
    };

    // A triangle of a mesh.
    struct Triangle {
        static constexpr std::uint64_t kType = HAYLEN_NAVIGATION2D_NAV_MESH2D_TRIANGLE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.navigation2d.NavMesh2D.Triangle";

        haylen::math::Vec2 a{};
        haylen::math::Vec2 b{};
        haylen::math::Vec2 c{};
        std::uint32_t area{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNavigation2DNavMesh2DTriangle toC(const Triangle& value) noexcept {
            HaylenNavigation2DNavMesh2DTriangle result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.a = haylen::core::ContractValues::toC(value.a);
            result.b = haylen::core::ContractValues::toC(value.b);
            result.c = haylen::core::ContractValues::toC(value.c);
            result.area = value.area;
            return result;
        }
        [[nodiscard]] static Triangle fromC(const HaylenNavigation2DNavMesh2DTriangle& value) noexcept {
            Triangle result;
            result.a = haylen::core::ContractValues::fromC(value.a);
            result.b = haylen::core::ContractValues::fromC(value.b);
            result.c = haylen::core::ContractValues::fromC(value.c);
            result.area = value.area;
            result.next = value.header.next;
            return result;
        }
    };

    // How the rebuilds of a mesh ended.
    struct Settled {
        static constexpr std::uint64_t kType = HAYLEN_NAVIGATION2D_NAV_MESH2D_SETTLED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.navigation2d.NavMesh2D.Settled";

        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNavigation2DNavMesh2DSettled toC(const Settled& value) noexcept {
            HaylenNavigation2DNavMesh2DSettled result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Settled fromC(const HaylenNavigation2DNavMesh2DSettled& value) noexcept {
            Settled result;
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.navigation2d.NavMesh2D";

    NavMesh2DClient() = default;
    explicit NavMesh2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenNavigation2DNavMesh2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getFacts == nullptr) {
            return "the function \"getFacts\"";
        }
        if (table->readAreas == nullptr) {
            return "the function \"readAreas\"";
        }
        if (table->getCounts == nullptr) {
            return "the function \"getCounts\"";
        }
        if (table->findNearest == nullptr) {
            return "the function \"findNearest\"";
        }
        if (table->findPath == nullptr) {
            return "the function \"findPath\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    // What a backend without a capability lacks, as the end of a sentence about the backend.
    static constexpr std::string_view kWithoutFiles = "reads and writes no files of meshes";
    static constexpr std::string_view kWithoutWalls = "finds no walls";
    static constexpr std::string_view kWithoutRandomPoints = "picks no random points";
    static constexpr std::string_view kWithoutObstacles = "carves no obstacles into its meshes";
    static constexpr std::string_view kWithoutLinks = "crosses no links";
    static constexpr std::string_view kWithoutRebuilds = "builds no part of a mesh again";
    static constexpr std::string_view kWithoutTriangles = "gives no triangles of its meshes";
    static constexpr std::string_view kWithoutCrowds = "moves no crowds";
    static constexpr std::string_view kWithoutDebugDrawing = "draws no debug view";

    // Finds the first function that the table lacks for a capability that the backend names, or gives for one that it does not name.
    [[nodiscard]] std::optional<haylen::core::ContractCapabilities::Mismatch> findMismatch(const NavigationCapabilities2D& capabilities) const noexcept {
        if (const auto found = haylen::core::ContractCapabilities::find("files", capabilities.files, {{"encode", table->encode != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("walls", capabilities.walls, {{"raycast", table->raycast != nullptr}, {"moveAlongSurface", table->moveAlongSurface != nullptr}, {"findDistanceToWall", table->findDistanceToWall != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("randomPoints", capabilities.randomPoints, {{"findRandomPoint", table->findRandomPoint != nullptr}, {"findRandomPointAround", table->findRandomPointAround != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("obstacles", capabilities.obstacles, {{"addObstacle", table->addObstacle != nullptr}, {"setObstacle", table->setObstacle != nullptr}, {"removeObstacle", table->removeObstacle != nullptr}, {"getObstacle", table->getObstacle != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("links", capabilities.links, {{"addLink", table->addLink != nullptr}, {"removeLink", table->removeLink != nullptr}, {"getLink", table->getLink != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("rebuilds", capabilities.rebuilds, {{"rebuild", table->rebuild != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find(capabilities.links ? "links" : capabilities.rebuilds ? "rebuilds" : "obstacles", capabilities.obstacles || capabilities.links || capabilities.rebuilds, {{"update", table->update != nullptr}, {"whenUpToDate", table->whenUpToDate != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("triangles", capabilities.triangles, {{"readTriangles", table->readTriangles != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("debugDrawing", capabilities.debugDrawing, {{"debugDraw", table->debugDraw != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("crowds", capabilities.crowds, {{"createCrowd", table->createCrowd != nullptr}})) {
            return found;
        }
        return std::nullopt;
    }

    void encode(HaylenSink pieces) const {
        if (table->encode == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend reads and writes no files of meshes.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->encode(self, pieces, failure.getError());
        failure.check(code, kName, "encode");
    }

    [[nodiscard]] NavMesh2DClient::Facts getFacts() const noexcept {
        HaylenNavigation2DNavMesh2DFacts result{};
        table->getFacts(self, &result);
        return NavMesh2DClient::Facts::fromC(result);
    }

    void readAreas(HaylenSink areas) const noexcept {
        table->readAreas(self, areas);
    }

    [[nodiscard]] NavMesh2DClient::Counts getCounts() const noexcept {
        HaylenNavigation2DNavMesh2DCounts result{};
        table->getCounts(self, &result);
        return NavMesh2DClient::Counts::fromC(result);
    }

    [[nodiscard]] NavMesh2DClient::Location findNearest(haylen::math::Vec2 point, const NavMesh2DClient::Query& query) const {
        const HaylenNavigation2DNavMesh2DQuery queryValue = NavMesh2DClient::Query::toC(query);
        HaylenNavigation2DNavMesh2DLocation result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findNearest(self, haylen::core::ContractValues::toC(point), &queryValue, &result, failure.getError());
        failure.check(code, kName, "findNearest");
        return NavMesh2DClient::Location::fromC(result);
    }

    [[nodiscard]] NavMesh2DClient::PathFacts findPath(haylen::math::Vec2 start, haylen::math::Vec2 goal, const NavMesh2DClient::Query& query, HaylenSink points) const {
        const HaylenNavigation2DNavMesh2DQuery queryValue = NavMesh2DClient::Query::toC(query);
        HaylenNavigation2DNavMesh2DPathFacts result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findPath(self, haylen::core::ContractValues::toC(start), haylen::core::ContractValues::toC(goal), &queryValue, points, &result, failure.getError());
        failure.check(code, kName, "findPath");
        return NavMesh2DClient::PathFacts::fromC(result);
    }

    [[nodiscard]] NavMesh2DClient::Hit raycast(haylen::math::Vec2 start, haylen::math::Vec2 end, const NavMesh2DClient::Query& query) const {
        if (table->raycast == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend finds no walls.");
        }
        const HaylenNavigation2DNavMesh2DQuery queryValue = NavMesh2DClient::Query::toC(query);
        HaylenNavigation2DNavMesh2DHit result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->raycast(self, haylen::core::ContractValues::toC(start), haylen::core::ContractValues::toC(end), &queryValue, &result, failure.getError());
        failure.check(code, kName, "raycast");
        return NavMesh2DClient::Hit::fromC(result);
    }

    [[nodiscard]] NavMesh2DClient::Location moveAlongSurface(haylen::math::Vec2 start, haylen::math::Vec2 end, const NavMesh2DClient::Query& query) const {
        if (table->moveAlongSurface == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend finds no walls.");
        }
        const HaylenNavigation2DNavMesh2DQuery queryValue = NavMesh2DClient::Query::toC(query);
        HaylenNavigation2DNavMesh2DLocation result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->moveAlongSurface(self, haylen::core::ContractValues::toC(start), haylen::core::ContractValues::toC(end), &queryValue, &result, failure.getError());
        failure.check(code, kName, "moveAlongSurface");
        return NavMesh2DClient::Location::fromC(result);
    }

    [[nodiscard]] NavMesh2DClient::WallHit findDistanceToWall(haylen::math::Vec2 point, float radius, const NavMesh2DClient::Query& query) const {
        if (table->findDistanceToWall == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend finds no walls.");
        }
        const HaylenNavigation2DNavMesh2DQuery queryValue = NavMesh2DClient::Query::toC(query);
        HaylenNavigation2DNavMesh2DWallHit result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findDistanceToWall(self, haylen::core::ContractValues::toC(point), radius, &queryValue, &result, failure.getError());
        failure.check(code, kName, "findDistanceToWall");
        return NavMesh2DClient::WallHit::fromC(result);
    }

    [[nodiscard]] NavMesh2DClient::Location findRandomPoint(std::uint64_t seed, const NavMesh2DClient::Query& query) const {
        if (table->findRandomPoint == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend picks no random points.");
        }
        const HaylenNavigation2DNavMesh2DQuery queryValue = NavMesh2DClient::Query::toC(query);
        HaylenNavigation2DNavMesh2DLocation result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findRandomPoint(self, seed, &queryValue, &result, failure.getError());
        failure.check(code, kName, "findRandomPoint");
        return NavMesh2DClient::Location::fromC(result);
    }

    [[nodiscard]] NavMesh2DClient::Location findRandomPointAround(haylen::math::Vec2 center, float radius, std::uint64_t seed, const NavMesh2DClient::Query& query) const {
        if (table->findRandomPointAround == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend picks no random points.");
        }
        const HaylenNavigation2DNavMesh2DQuery queryValue = NavMesh2DClient::Query::toC(query);
        HaylenNavigation2DNavMesh2DLocation result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findRandomPointAround(self, haylen::core::ContractValues::toC(center), radius, seed, &queryValue, &result, failure.getError());
        failure.check(code, kName, "findRandomPointAround");
        return NavMesh2DClient::Location::fromC(result);
    }

    [[nodiscard]] std::uint32_t addObstacle(const NavMesh2DClient::Obstacle& obstacle) const {
        if (table->addObstacle == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend carves no obstacles into its meshes.");
        }
        const HaylenNavigation2DNavMesh2DObstacle obstacleValue = NavMesh2DClient::Obstacle::toC(obstacle);
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addObstacle(self, &obstacleValue, &result, failure.getError());
        failure.check(code, kName, "addObstacle");
        return result;
    }

    void setObstacle(std::uint32_t id, const NavMesh2DClient::Obstacle& obstacle) const {
        if (table->setObstacle == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend carves no obstacles into its meshes.");
        }
        const HaylenNavigation2DNavMesh2DObstacle obstacleValue = NavMesh2DClient::Obstacle::toC(obstacle);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setObstacle(self, id, &obstacleValue, failure.getError());
        failure.check(code, kName, "setObstacle");
    }

    [[nodiscard]] bool removeObstacle(std::uint32_t id) const {
        if (table->removeObstacle == nullptr) {
            return false;
        }
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeObstacle(self, id, &result, failure.getError());
        failure.check(code, kName, "removeObstacle");
        return result;
    }

    [[nodiscard]] NavMesh2DClient::FoundObstacle getObstacle(std::uint32_t id) const {
        if (table->getObstacle == nullptr) {
            return {};
        }
        HaylenNavigation2DNavMesh2DFoundObstacle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getObstacle(self, id, &result, failure.getError());
        failure.check(code, kName, "getObstacle");
        return NavMesh2DClient::FoundObstacle::fromC(result);
    }

    [[nodiscard]] std::uint32_t addLink(const Link2D& link) const {
        if (table->addLink == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend crosses no links.");
        }
        const HaylenNavigation2DLink2D linkValue = Link2D::toC(link);
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addLink(self, &linkValue, &result, failure.getError());
        failure.check(code, kName, "addLink");
        return result;
    }

    [[nodiscard]] bool removeLink(std::uint32_t id) const {
        if (table->removeLink == nullptr) {
            return false;
        }
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeLink(self, id, &result, failure.getError());
        failure.check(code, kName, "removeLink");
        return result;
    }

    [[nodiscard]] NavMesh2DClient::FoundLink getLink(std::uint32_t id) const {
        if (table->getLink == nullptr) {
            return {};
        }
        HaylenNavigation2DNavMesh2DFoundLink result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getLink(self, id, &result, failure.getError());
        failure.check(code, kName, "getLink");
        return NavMesh2DClient::FoundLink::fromC(result);
    }

    void rebuild(const NavGeometry2D& geometry, haylen::math::Rect2D area) const {
        if (table->rebuild == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend builds no part of a mesh again.");
        }
        const HaylenNavigation2DNavGeometry2D geometryValue = NavGeometry2D::toC(geometry);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->rebuild(self, &geometryValue, haylen::core::ContractValues::toC(area), failure.getError());
        failure.check(code, kName, "rebuild");
    }

    void update() const {
        if (table->update == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, failure.getError());
        failure.check(code, kName, "update");
    }

    void whenUpToDate(HaylenCallback done) const noexcept {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(done);
        });
        // clang-format on
        if (table->whenUpToDate == nullptr) {
            return;
        }
        handed.pass();
        table->whenUpToDate(self, done);
    }

    void readTriangles(HaylenSink triangles) const {
        if (table->readTriangles == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend gives no triangles of its meshes.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readTriangles(self, triangles, failure.getError());
        failure.check(code, kName, "readTriangles");
    }

    void debugDraw(haylen::debug::DebugDrawClient target) const {
        if (table->debugDraw == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend draws no debug view.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->debugDraw(self, target.getObject(), failure.getError());
        failure.check(code, kName, "debugDraw");
    }

    [[nodiscard]] Crowd2DClient createCrowd(const Crowd2DClient::Options& options) const {
        if (table->createCrowd == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend moves no crowds.");
        }
        const HaylenNavigation2DCrowd2DOptions optionsValue = Crowd2DClient::Options::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->createCrowd(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "createCrowd");
        failure.requireWhole<Crowd2DClient>(result, kName, "createCrowd");
        return Crowd2DClient(result);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenNavigation2DNavMesh2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::navigation2d

namespace haylen::core {

template <> struct EnumNames<haylen::navigation2d::NavMesh2DClient::PathStatus> : EnumTable<haylen::navigation2d::NavMesh2DClient::PathStatus> {
    static constexpr std::array<Entry, 3> kNames{{{"complete", Value::Complete}, {"partial", Value::Partial}, {"outside", Value::Outside}}};
};

template <> struct EnumNames<haylen::navigation2d::NavMesh2DClient::ObstacleShape> : EnumTable<haylen::navigation2d::NavMesh2DClient::ObstacleShape> {
    static constexpr std::array<Entry, 3> kNames{{{"circle", Value::Circle}, {"box", Value::Box}, {"polygon", Value::Polygon}}};
};

} // namespace haylen::core
