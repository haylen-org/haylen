#include "2d/navigation/ContractTypes2D.hpp"

#include <cstddef>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "haylen/core/ContractValues.hpp"

namespace haylen::navigation2d {

const NavQueryFilter2D ContractTypes2D::kDefaultFilter;

HaylenSink ContractTypes2D::appendBytesTo(std::vector<std::uint8_t>& bytes) noexcept {
    return {.write = &ContractTypes2D::appendBytes, .user = &bytes};
}

HaylenSink ContractTypes2D::appendAreasTo(std::vector<std::string>& areas) noexcept {
    return {.write = &ContractTypes2D::appendArea, .user = &areas};
}

HaylenSink ContractTypes2D::appendPointsTo(NavMesh2D::Path& path) noexcept {
    return {.write = &ContractTypes2D::appendPoint, .user = &path};
}

HaylenSink ContractTypes2D::appendTrianglesTo(NavMesh2D::Triangles& triangles) noexcept {
    return {.write = &ContractTypes2D::appendTriangle, .user = &triangles};
}

void ContractTypes2D::appendBytes(void* user, const void* item) noexcept {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const NavMesh2DClient::Piece piece = NavMesh2DClient::Piece::fromC(*static_cast<const HaylenNavigation2DNavMesh2DPiece*>(item));
        auto& bytes = *static_cast<std::vector<std::uint8_t>*>(user);
        for (const std::byte value : piece.data) {
            bytes.push_back(static_cast<std::uint8_t>(value));
        }
    });
    // clang-format on
}

void ContractTypes2D::appendArea(void* user, const void* item) noexcept {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const NavMesh2DClient::Area area = NavMesh2DClient::Area::fromC(*static_cast<const HaylenNavigation2DNavMesh2DArea*>(item));
        static_cast<std::vector<std::string>*>(user)->emplace_back(area.name);
    });
    // clang-format on
}

void ContractTypes2D::appendPoint(void* user, const void* item) noexcept {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const NavMesh2DClient::PathPoint point = NavMesh2DClient::PathPoint::fromC(*static_cast<const HaylenNavigation2DNavMesh2DPathPoint*>(item));
        auto& path = *static_cast<NavMesh2D::Path*>(user);
        path.points.push_back(point.position);
        path.links.push_back(point.link);
    });
    // clang-format on
}

void ContractTypes2D::appendTriangle(void* user, const void* item) noexcept {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const NavMesh2DClient::Triangle triangle = NavMesh2DClient::Triangle::fromC(*static_cast<const HaylenNavigation2DNavMesh2DTriangle*>(item));
        auto& triangles = *static_cast<NavMesh2D::Triangles*>(user);
        triangles.corners.push_back(triangle.a);
        triangles.corners.push_back(triangle.b);
        triangles.corners.push_back(triangle.c);
        triangles.areas.push_back(static_cast<std::uint8_t>(triangle.area));
    });
    // clang-format on
}

BakeSettings2D ContractTypes2D::toContract(const NavMeshSettings2D& value) noexcept {
    return {.tileSize = value.tileSize, .maxObstacles = static_cast<std::uint32_t>(value.maxObstacles), .hasBounds = value.bounds.has_value(), .bounds = value.bounds.value_or(math::Rect2D())};
}

NavMeshSettings2D ContractTypes2D::fromContract(const BakeSettings2D& value) noexcept {
    return {.tileSize = value.tileSize, .maxObstacles = value.maxObstacles, .bounds = value.hasBounds ? std::optional<math::Rect2D>(value.bounds) : std::nullopt};
}

AreaCosts2D ContractTypes2D::toContract(const NavQueryFilter2D& value) noexcept {
    return {.costs = value.getCosts(), .excludedAreas = value.getExcludedAreas()};
}

NavMesh2DClient::Query ContractTypes2D::toContract(const NavMesh2D::QueryOptions& value) noexcept {
    const NavQueryFilter2D& filter = value.filter != nullptr ? *value.filter : kDefaultFilter;
    return {
        .filter = toContract(filter),
        .searchExtents = value.searchExtents,
        .maxNodes = static_cast<std::uint32_t>(value.maxNodes),
        .maxPolygons = static_cast<std::uint32_t>(value.maxPolygons),
        .maxPoints = static_cast<std::uint32_t>(value.maxPoints),
        .radius = value.radius,
    };
}

NavQueryFilter2D ContractTypes2D::fromContract(const AreaCosts2D& value) {
    return {value.costs, value.excludedAreas};
}

NavMesh2D::QueryOptions ContractTypes2D::fromContract(const NavMesh2DClient::Query& value, const NavQueryFilter2D& filter) noexcept {
    return {.filter = &filter, .searchExtents = value.searchExtents, .maxNodes = value.maxNodes, .maxPolygons = value.maxPolygons, .maxPoints = value.maxPoints, .radius = value.radius};
}

Link2D ContractTypes2D::toContract(const NavLink2D& value) noexcept {
    return {.start = value.start, .end = value.end, .radius = value.radius, .bidirectional = value.bidirectional, .kind = toEnum<LinkKind2D>(value.kind), .area = value.area};
}

NavLink2D ContractTypes2D::fromContract(const Link2D& value) {
    return {.start = value.start, .end = value.end, .radius = value.radius, .bidirectional = value.bidirectional, .kind = toEnum<NavLink2D::Kind>(value.kind), .area = std::string(value.area)};
}

NavMesh2DClient::Obstacle ContractTypes2D::toContract(const NavObstacle2D& value, std::vector<float>& points) {
    points.clear();
    for (const math::Vec2 point : value.points) {
        points.push_back(point.x);
        points.push_back(point.y);
    }

    return {.shape = toEnum<NavMesh2DClient::ObstacleShape>(value.shape), .position = value.position, .radius = value.radius, .halfExtents = value.halfExtents, .rotation = value.rotation, .points = points};
}

NavObstacle2D ContractTypes2D::fromContract(const NavMesh2DClient::Obstacle& value) {
    if (value.points.size() % 2 != 0) {
        throw std::invalid_argument("The points of an obstacle of a navigation mesh need two numbers each.");
    }

    NavObstacle2D obstacle{.shape = toEnum<NavObstacle2D::Shape>(value.shape), .position = value.position, .radius = value.radius, .halfExtents = value.halfExtents, .rotation = value.rotation};
    for (std::size_t index = 0; index < value.points.size(); index += 2) {
        obstacle.points.push_back({value.points[index], value.points[index + 1]});
    }

    return obstacle;
}

NavMesh2DClient::Location ContractTypes2D::toContract(const std::optional<NavMesh2D::Location>& value) noexcept {
    if (!value) {
        return {};
    }

    return {.found = true, .position = value->position, .polygon = value->polygon, .area = value->area};
}

std::optional<NavMesh2D::Location> ContractTypes2D::fromContract(const NavMesh2DClient::Location& value) {
    if (!value.found) {
        return std::nullopt;
    }
    if (value.area > SourceGeometry2D::kMaxAreas) {
        throw std::runtime_error("A 2D navigation backend of a plugin answered a point in area " + std::to_string(value.area) + ", while a navigation mesh holds the areas from 0 to 63.");
    }

    return NavMesh2D::Location{.position = value.position, .polygon = value.polygon, .area = static_cast<std::uint8_t>(value.area)};
}

NavGeometry2D ContractTypes2D::toContract(const SourceGeometry2D& value, GeometryLists& lists) {
    lists.areas.clear();
    for (const std::string& area : value.getAreas()) {
        lists.areas.push_back(core::ContractValues::toC(std::string_view(area)));
    }

    lists.points.clear();
    lists.polygons.clear();
    lists.polygonAreas.clear();
    for (const SourceGeometry2D::Polygon& polygon : value.getPolygons()) {
        for (const math::Vec2 point : polygon.points) {
            lists.points.push_back(point.x);
            lists.points.push_back(point.y);
        }

        lists.polygons.push_back(static_cast<std::uint32_t>(polygon.points.size()));
        lists.polygonAreas.push_back(polygon.area);
    }

    lists.links.clear();
    for (const NavLink2D& link : value.getLinks()) {
        lists.links.push_back(Link2D::toC(toContract(link)));
    }

    return {.areas = lists.areas, .points = lists.points, .polygons = lists.polygons, .polygonAreas = lists.polygonAreas, .links = lists.links};
}

std::shared_ptr<const SourceGeometry2D> ContractTypes2D::fromContract(const NavGeometry2D& value) {
    std::vector<std::string> areas;
    areas.reserve(value.areas.size());
    for (const HaylenString area : value.areas) {
        areas.emplace_back(core::ContractValues::fromC(area));
    }

    std::vector<NavLink2D> links;
    links.reserve(value.links.size());
    for (const HaylenNavigation2DLink2D& link : value.links) {
        links.push_back(fromContract(Link2D::fromC(link)));
    }

    const SourceGeometry2D::Lists lists{.areas = areas, .points = value.points, .polygons = value.polygons, .polygonAreas = value.polygonAreas, .links = links};
    return std::make_shared<const SourceGeometry2D>(SourceGeometry2D::fromLists(lists));
}

Crowd2DClient::Options ContractTypes2D::toContract(const Crowd2D::Options& value) noexcept {
    return {.maxAgents = static_cast<std::uint32_t>(value.maxAgents), .maxAgentRadius = value.maxAgentRadius, .pathBudget = static_cast<std::uint32_t>(value.pathBudget)};
}

Crowd2D::Options ContractTypes2D::fromContract(const Crowd2DClient::Options& value) noexcept {
    return {.maxAgents = value.maxAgents, .maxAgentRadius = value.maxAgentRadius, .pathBudget = value.pathBudget};
}

Crowd2DClient::Agent ContractTypes2D::toContract(const Crowd2D::AgentOptions& value) noexcept {
    return {
        .position = value.position,
        .radius = value.radius,
        .maxSpeed = value.maxSpeed,
        .maxAcceleration = value.maxAcceleration,
        .collisionRange = value.collisionRange,
        .pathOptimizationRange = value.pathOptimizationRange,
        .separationWeight = value.separationWeight,
        .avoidance = toEnum<Crowd2DClient::Avoidance>(value.avoidance),
        .anticipateTurns = value.anticipateTurns,
        .optimizeVisibility = value.optimizeVisibility,
        .optimizeTopology = value.optimizeTopology,
        .separation = value.separation,
        .filter = static_cast<std::uint32_t>(value.filter),
        .linkTraversal = toEnum<Crowd2DClient::LinkTraversal>(value.linkTraversal),
        .climbSpeed = value.climbSpeed,
    };
}

Crowd2D::AgentOptions ContractTypes2D::fromContract(const Crowd2DClient::Agent& value) noexcept {
    return {
        .position = value.position,
        .radius = value.radius,
        .maxSpeed = value.maxSpeed,
        .maxAcceleration = value.maxAcceleration,
        .collisionRange = value.collisionRange,
        .pathOptimizationRange = value.pathOptimizationRange,
        .separationWeight = value.separationWeight,
        .avoidance = toEnum<Crowd2D::Avoidance>(value.avoidance),
        .anticipateTurns = value.anticipateTurns,
        .optimizeVisibility = value.optimizeVisibility,
        .optimizeTopology = value.optimizeTopology,
        .separation = value.separation,
        .filter = value.filter,
        .linkTraversal = toEnum<Crowd2D::LinkTraversal>(value.linkTraversal),
        .climbSpeed = value.climbSpeed,
    };
}

Crowd2DClient::LinkEntry ContractTypes2D::toContract(const Crowd2D::LinkEntry& value) noexcept {
    return {.agent = value.agent, .link = value.link, .kind = toEnum<LinkKind2D>(value.kind), .start = value.start, .end = value.end};
}

Crowd2D::LinkEntry ContractTypes2D::fromContract(const Crowd2DClient::LinkEntry& value) noexcept {
    return {.agent = value.agent, .link = value.link, .kind = toEnum<NavLink2D::Kind>(value.kind), .start = value.start, .end = value.end};
}

} // namespace haylen::navigation2d
