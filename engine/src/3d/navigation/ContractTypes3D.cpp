#include "3d/navigation/ContractTypes3D.hpp"

#include <cstddef>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "haylen/3d/navigation/AreaVolume3D.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::navigation3d {

const NavQueryFilter3D ContractTypes3D::kDefaultFilter;

HaylenSink ContractTypes3D::appendBytesTo(std::vector<std::uint8_t>& bytes) noexcept {
    return {.write = &ContractTypes3D::appendBytes, .user = &bytes};
}

HaylenSink ContractTypes3D::appendAreasTo(std::vector<std::string>& areas) noexcept {
    return {.write = &ContractTypes3D::appendArea, .user = &areas};
}

HaylenSink ContractTypes3D::appendPointsTo(NavMesh3D::Path& path) noexcept {
    return {.write = &ContractTypes3D::appendPoint, .user = &path};
}

HaylenSink ContractTypes3D::appendTrianglesTo(NavMesh3D::Triangles& triangles) noexcept {
    return {.write = &ContractTypes3D::appendTriangle, .user = &triangles};
}

void ContractTypes3D::appendBytes(void* user, const void* item) noexcept {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const NavMesh3DClient::Piece piece = NavMesh3DClient::Piece::fromC(*static_cast<const HaylenNavigation3DNavMesh3DPiece*>(item));
        auto& bytes = *static_cast<std::vector<std::uint8_t>*>(user);
        for (const std::byte value : piece.data) {
            bytes.push_back(static_cast<std::uint8_t>(value));
        }
    });
    // clang-format on
}

void ContractTypes3D::appendArea(void* user, const void* item) noexcept {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const NavMesh3DClient::Area area = NavMesh3DClient::Area::fromC(*static_cast<const HaylenNavigation3DNavMesh3DArea*>(item));
        static_cast<std::vector<std::string>*>(user)->emplace_back(area.name);
    });
    // clang-format on
}

void ContractTypes3D::appendPoint(void* user, const void* item) noexcept {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const NavMesh3DClient::PathPoint point = NavMesh3DClient::PathPoint::fromC(*static_cast<const HaylenNavigation3DNavMesh3DPathPoint*>(item));
        auto& path = *static_cast<NavMesh3D::Path*>(user);
        path.points.push_back(point.position);
        path.links.push_back(point.link);
    });
    // clang-format on
}

void ContractTypes3D::appendTriangle(void* user, const void* item) noexcept {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const NavMesh3DClient::Triangle triangle = NavMesh3DClient::Triangle::fromC(*static_cast<const HaylenNavigation3DNavMesh3DTriangle*>(item));
        auto& triangles = *static_cast<NavMesh3D::Triangles*>(user);
        triangles.corners.push_back(triangle.a);
        triangles.corners.push_back(triangle.b);
        triangles.corners.push_back(triangle.c);
        triangles.areas.push_back(static_cast<std::uint8_t>(triangle.area));
    });
    // clang-format on
}

BakeSettings3D ContractTypes3D::toContract(const NavMeshSettings3D& value) noexcept {
    return {
        .cellSize = value.cellSize,
        .cellHeight = value.cellHeight,
        .agentHeight = value.agentHeight,
        .agentRadius = value.agentRadius,
        .agentMaxClimb = value.agentMaxClimb,
        .agentMaxSlope = value.agentMaxSlope,
        .regionMinArea = value.regionMinArea,
        .regionMergeArea = value.regionMergeArea,
        .edgeMaxLength = value.edgeMaxLength,
        .edgeMaxError = value.edgeMaxError,
        .polygonMaxVertices = static_cast<std::uint32_t>(value.polygonMaxVertices),
        .detailSampleDistance = value.detailSampleDistance,
        .detailSampleMaxError = value.detailSampleMaxError,
        .partition = toEnum<Partition3D>(value.partition),
        .tileSize = value.tileSize,
        .filterLowObstacles = value.filterLowObstacles,
        .filterLedges = value.filterLedges,
        .filterLowCeilings = value.filterLowCeilings,
        .obstacles = value.obstacles,
        .maxObstacles = static_cast<std::uint32_t>(value.maxObstacles),
        .hasBounds = value.bounds.has_value(),
        .bounds = value.bounds.value_or(math::Box3D()),
    };
}

NavMeshSettings3D ContractTypes3D::fromContract(const BakeSettings3D& value) noexcept {
    return {
        .cellSize = value.cellSize,
        .cellHeight = value.cellHeight,
        .agentHeight = value.agentHeight,
        .agentRadius = value.agentRadius,
        .agentMaxClimb = value.agentMaxClimb,
        .agentMaxSlope = value.agentMaxSlope,
        .regionMinArea = value.regionMinArea,
        .regionMergeArea = value.regionMergeArea,
        .edgeMaxLength = value.edgeMaxLength,
        .edgeMaxError = value.edgeMaxError,
        .polygonMaxVertices = value.polygonMaxVertices,
        .detailSampleDistance = value.detailSampleDistance,
        .detailSampleMaxError = value.detailSampleMaxError,
        .partition = toEnum<NavMeshSettings3D::Partition>(value.partition),
        .tileSize = value.tileSize,
        .filterLowObstacles = value.filterLowObstacles,
        .filterLedges = value.filterLedges,
        .filterLowCeilings = value.filterLowCeilings,
        .obstacles = value.obstacles,
        .maxObstacles = value.maxObstacles,
        .bounds = value.hasBounds ? std::optional<math::Box3D>(value.bounds) : std::nullopt,
    };
}

AreaCosts3D ContractTypes3D::toContract(const NavQueryFilter3D& value) noexcept {
    return {.costs = value.getCosts(), .excludedAreas = value.getExcludedAreas()};
}

NavMesh3DClient::Query ContractTypes3D::toContract(const NavMesh3D::QueryOptions& value) noexcept {
    const NavQueryFilter3D& filter = value.filter != nullptr ? *value.filter : kDefaultFilter;
    return {
        .filter = toContract(filter),
        .searchExtents = value.searchExtents,
        .maxNodes = static_cast<std::uint32_t>(value.maxNodes),
        .maxPolygons = static_cast<std::uint32_t>(value.maxPolygons),
        .maxPoints = static_cast<std::uint32_t>(value.maxPoints),
    };
}

NavQueryFilter3D ContractTypes3D::fromContract(const AreaCosts3D& value) {
    return {value.costs, value.excludedAreas};
}

NavMesh3D::QueryOptions ContractTypes3D::fromContract(const NavMesh3DClient::Query& value, const NavQueryFilter3D& filter) noexcept {
    return {.filter = &filter, .searchExtents = value.searchExtents, .maxNodes = value.maxNodes, .maxPolygons = value.maxPolygons, .maxPoints = value.maxPoints};
}

Link3D ContractTypes3D::toContract(const NavLink3D& value) noexcept {
    return {.start = value.start, .end = value.end, .radius = value.radius, .bidirectional = value.bidirectional, .kind = toEnum<LinkKind3D>(value.kind), .area = value.area};
}

NavLink3D ContractTypes3D::fromContract(const Link3D& value) {
    return {.start = value.start, .end = value.end, .radius = value.radius, .bidirectional = value.bidirectional, .kind = toEnum<NavLink3D::Kind>(value.kind), .area = std::string(value.area)};
}

NavMesh3DClient::Obstacle ContractTypes3D::toContract(const NavObstacle3D& value) noexcept {
    return {.shape = toEnum<NavMesh3DClient::ObstacleShape>(value.shape), .position = value.position, .radius = value.radius, .height = value.height, .halfExtents = value.halfExtents, .yaw = value.yaw};
}

NavObstacle3D ContractTypes3D::fromContract(const NavMesh3DClient::Obstacle& value) noexcept {
    return {.shape = toEnum<NavObstacle3D::Shape>(value.shape), .position = value.position, .radius = value.radius, .height = value.height, .halfExtents = value.halfExtents, .yaw = value.yaw};
}

NavMesh3DClient::Location ContractTypes3D::toContract(const std::optional<NavMesh3D::Location>& value) noexcept {
    if (!value) {
        return {};
    }

    return {.found = true, .position = value->position, .polygon = value->polygon, .area = value->area};
}

std::optional<NavMesh3D::Location> ContractTypes3D::fromContract(const NavMesh3DClient::Location& value) {
    if (!value.found) {
        return std::nullopt;
    }
    if (value.area > SourceGeometry3D::kMaxAreas) {
        throw std::runtime_error("A 3D navigation backend of a plugin answered a point in area " + std::to_string(value.area) + ", while a navigation mesh holds the areas from 0 to 63.");
    }

    return NavMesh3D::Location{.position = value.position, .polygon = value.polygon, .area = static_cast<std::uint8_t>(value.area)};
}

NavGeometry3D ContractTypes3D::toContract(const SourceGeometry3D& value, GeometryLists& lists) {
    lists.areas.clear();
    for (const std::string& area : value.getAreas()) {
        lists.areas.push_back(core::ContractValues::toC(std::string_view(area)));
    }

    lists.triangles.assign(value.getTriangles().begin(), value.getTriangles().end());
    lists.triangleAreas.assign(value.getTriangleAreas().begin(), value.getTriangleAreas().end());

    lists.volumes.clear();
    for (const SourceGeometry3D::MarkedVolume& volume : value.getVolumes()) {
        lists.volumes.push_back(AreaVolume3D::toC({.outline = volume.outline, .bottom = volume.bottom, .top = volume.top, .area = volume.area}));
    }

    lists.links.clear();
    for (const NavLink3D& link : value.getLinks()) {
        lists.links.push_back(Link3D::toC(toContract(link)));
    }

    return {.areas = lists.areas, .vertices = value.getVertices(), .triangles = lists.triangles, .triangleAreas = lists.triangleAreas, .volumes = lists.volumes, .links = lists.links};
}

// The outline of a marked volume holds the bottom as the height of each corner, so a volume takes the corners as they are.
std::shared_ptr<const SourceGeometry3D> ContractTypes3D::fromContract(const NavGeometry3D& value) {
    std::vector<std::string> areas;
    areas.reserve(value.areas.size());
    for (const HaylenString area : value.areas) {
        areas.emplace_back(core::ContractValues::fromC(area));
    }

    std::vector<SourceGeometry3D::Volume> volumes;
    volumes.reserve(value.volumes.size());
    for (const HaylenNavigation3DAreaVolume3D& crossing : value.volumes) {
        const AreaVolume3D volume = AreaVolume3D::fromC(crossing);
        if (volume.outline.size() % 3 != 0) {
            throw std::invalid_argument("The outline of a volume of the geometry of a navigation mesh needs three numbers for each corner.");
        }
        if (volume.area > areas.size()) {
            throw std::invalid_argument("A volume of the geometry of a navigation mesh names area " + std::to_string(volume.area) + ", but the geometry holds " + std::to_string(areas.size()) + " areas besides \"none\".");
        }

        SourceGeometry3D::Volume& added = volumes.emplace_back();
        added.bottom = volume.bottom;
        added.top = volume.top;
        added.area = volume.area == 0 ? std::string(SourceGeometry3D::kNone) : areas[volume.area - 1];
        for (std::size_t corner = 0; corner < volume.outline.size(); corner += 3) {
            added.outline.push_back({volume.outline[corner], volume.outline[corner + 1], volume.outline[corner + 2]});
        }
    }

    std::vector<NavLink3D> links;
    links.reserve(value.links.size());
    for (const HaylenNavigation3DLink3D& link : value.links) {
        links.push_back(fromContract(Link3D::fromC(link)));
    }

    const SourceGeometry3D::Lists lists{.areas = areas, .vertices = value.vertices, .triangles = value.triangles, .triangleAreas = value.triangleAreas, .volumes = volumes, .links = links};
    return std::make_shared<const SourceGeometry3D>(SourceGeometry3D::fromLists(lists));
}

Crowd3DClient::Options ContractTypes3D::toContract(const Crowd3D::Options& value) noexcept {
    return {.maxAgents = static_cast<std::uint32_t>(value.maxAgents), .maxAgentRadius = value.maxAgentRadius, .pathBudget = static_cast<std::uint32_t>(value.pathBudget)};
}

Crowd3D::Options ContractTypes3D::fromContract(const Crowd3DClient::Options& value) noexcept {
    return {.maxAgents = value.maxAgents, .maxAgentRadius = value.maxAgentRadius, .pathBudget = value.pathBudget};
}

Crowd3DClient::Agent ContractTypes3D::toContract(const Crowd3D::AgentOptions& value) noexcept {
    return {
        .position = value.position,
        .radius = value.radius,
        .height = value.height,
        .maxSpeed = value.maxSpeed,
        .maxAcceleration = value.maxAcceleration,
        .collisionRange = value.collisionRange,
        .pathOptimizationRange = value.pathOptimizationRange,
        .separationWeight = value.separationWeight,
        .avoidance = toEnum<Crowd3DClient::Avoidance>(value.avoidance),
        .anticipateTurns = value.anticipateTurns,
        .optimizeVisibility = value.optimizeVisibility,
        .optimizeTopology = value.optimizeTopology,
        .separation = value.separation,
        .filter = static_cast<std::uint32_t>(value.filter),
        .linkTraversal = toEnum<Crowd3DClient::LinkTraversal>(value.linkTraversal),
        .jumpHeight = value.jumpHeight,
        .climbSpeed = value.climbSpeed,
    };
}

Crowd3D::AgentOptions ContractTypes3D::fromContract(const Crowd3DClient::Agent& value) noexcept {
    return {
        .position = value.position,
        .radius = value.radius,
        .height = value.height,
        .maxSpeed = value.maxSpeed,
        .maxAcceleration = value.maxAcceleration,
        .collisionRange = value.collisionRange,
        .pathOptimizationRange = value.pathOptimizationRange,
        .separationWeight = value.separationWeight,
        .avoidance = toEnum<Crowd3D::Avoidance>(value.avoidance),
        .anticipateTurns = value.anticipateTurns,
        .optimizeVisibility = value.optimizeVisibility,
        .optimizeTopology = value.optimizeTopology,
        .separation = value.separation,
        .filter = value.filter,
        .linkTraversal = toEnum<Crowd3D::LinkTraversal>(value.linkTraversal),
        .jumpHeight = value.jumpHeight,
        .climbSpeed = value.climbSpeed,
    };
}

Crowd3DClient::LinkEntry ContractTypes3D::toContract(const Crowd3D::LinkEntry& value) noexcept {
    return {.agent = value.agent, .link = value.link, .kind = toEnum<LinkKind3D>(value.kind), .start = value.start, .end = value.end};
}

Crowd3D::LinkEntry ContractTypes3D::fromContract(const Crowd3DClient::LinkEntry& value) noexcept {
    return {.agent = value.agent, .link = value.link, .kind = toEnum<NavLink3D::Kind>(value.kind), .start = value.start, .end = value.end};
}

} // namespace haylen::navigation3d
