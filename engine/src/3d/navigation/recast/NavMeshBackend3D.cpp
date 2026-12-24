#include "3d/navigation/recast/NavMeshBackend3D.hpp"

#include <DetourCommon.h>
#include <DetourNavMesh.h>
#include <DetourNavMeshQuery.h>

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <utility>

#include "3d/navigation/NavigationDrawing3D.hpp"
#include "3d/navigation/recast/AreaFilter.hpp"
#include "3d/navigation/recast/CrowdBackend3D.hpp"
#include "3d/navigation/recast/DetourVector.hpp"
#include "3d/navigation/recast/NavMeshFile.hpp"
#include "3d/navigation/recast/NavMeshState.hpp"
#include "3d/navigation/recast/NearestPolygon.hpp"
#include "3d/navigation/recast/RandomPoints.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/debug/DebugDrawClient.hpp"

namespace haylen::navigation3d::recast {

NavMeshBackend3D::NavMeshBackend3D(std::shared_ptr<NavMeshState> value) : state(std::move(value)) {}

NavMeshBackend3D::~NavMeshBackend3D() = default;

std::vector<std::uint8_t> NavMeshBackend3D::encode() const {
    return NavMeshFile::encode(state->getContents());
}

const NavMeshSettings3D& NavMeshBackend3D::getSettings() const noexcept {
    return state->settings;
}

const math::Box3D& NavMeshBackend3D::getBounds() const noexcept {
    return state->grid.bounds;
}

std::size_t NavMeshBackend3D::getTileCount() const noexcept {
    std::size_t count = 0;
    for (const NavMeshState::Column& column : state->columns) {
        count += column.tiles.size();
    }

    return count;
}

std::size_t NavMeshBackend3D::getPolygonCount() const noexcept {
    std::size_t count = 0;
    const dtNavMesh& detour = *state->mesh;
    for (int index = 0; index < detour.getMaxTiles(); ++index) {
        const dtMeshTile* tile = detour.getTile(index);
        if (tile->header != nullptr) {
            count += static_cast<std::size_t>(tile->header->polyCount - tile->header->offMeshConCount);
        }
    }

    return count;
}

const std::vector<std::string>& NavMeshBackend3D::getAreas() const noexcept {
    return state->areas;
}

std::size_t NavMeshBackend3D::getPolygonRoom(const NavMesh3D::QueryOptions& options) noexcept {
    return std::min(options.maxPolygons, NavMeshState::kMaxQueryNodes);
}

std::optional<NavMesh3D::Location> NavMeshBackend3D::findNearest(math::Vec3 point, const NavMesh3D::QueryOptions& options) const {
    const dtNavMeshQuery& query = state->getQuery(options.maxNodes);
    const AreaFilter filter(options.filter != nullptr ? *options.filter : NavQueryFilter3D{});
    const NearestPolygon::Result nearest = NearestPolygon::find(query, state->grid, point, options.searchExtents, filter);
    if (nearest.polygon == 0) {
        return std::nullopt;
    }

    return state->locate(nearest.polygon, nearest.position);
}

NavMesh3D::Path NavMeshBackend3D::findPath(math::Vec3 start, math::Vec3 goal, const NavMesh3D::QueryOptions& options) const {
    NavMesh3D::Path path;
    const std::optional<NavMesh3D::Location> from = findNearest(start, options);
    const std::optional<NavMesh3D::Location> to = findNearest(goal, options);
    if (!from || !to) {
        path.status = NavMesh3D::Path::Status::Outside;
        return path;
    }

    dtNavMeshQuery& query = state->getQuery(options.maxNodes);
    const AreaFilter filter(options.filter != nullptr ? *options.filter : NavQueryFilter3D{});
    const std::array<float, 3> startPoint = DetourVector::of(from->position);
    std::array<float, 3> endPoint = DetourVector::of(to->position);
    const std::size_t polygonRoom = getPolygonRoom(options);
    state->polygons.resize(polygonRoom);
    int polygonCount = 0;

    // The search costs a step between polygons by the middles of their edges, which bends paths on wide polygons, so it also casts rays from the polygons it reaches and takes the straight way where one is clear.
    if (dtStatusFailed(query.initSlicedFindPath(from->polygon, to->polygon, startPoint.data(), endPoint.data(), &filter, DT_FINDPATH_ANY_ANGLE))) {
        path.status = NavMesh3D::Path::Status::Outside;
        return path;
    }
    const dtStatus searched = query.updateSlicedFindPath(static_cast<int>(options.maxNodes), nullptr);
    const dtStatus status = query.finalizeSlicedFindPath(state->polygons.data(), &polygonCount, static_cast<int>(polygonRoom));
    if (dtStatusFailed(status) || polygonCount == 0) {
        path.status = NavMesh3D::Path::Status::Outside;
        return path;
    }

    // A corridor that ends elsewhere than the goal ends at the point of its last polygon closest to the goal.
    const dtPolyRef last = state->polygons[static_cast<std::size_t>(polygonCount) - 1];
    const bool partial = last != to->polygon || dtStatusInProgress(searched) || dtStatusDetail(status, DT_PARTIAL_RESULT) || dtStatusDetail(status, DT_OUT_OF_NODES) || dtStatusDetail(status, DT_BUFFER_TOO_SMALL);
    path.status = partial ? NavMesh3D::Path::Status::Partial : NavMesh3D::Path::Status::Complete;
    if (last != to->polygon) {
        query.closestPointOnPoly(last, endPoint.data(), endPoint.data(), nullptr);
    }

    // A straight path turns at most at both ends of each edge that its corridor crosses.
    const std::size_t pointRoom = std::min(options.maxPoints, static_cast<std::size_t>(polygonCount) * 2 + 2);
    state->points.resize(pointRoom * 3);
    state->pointFlags.resize(pointRoom);
    state->pointPolygons.resize(pointRoom);
    int pointCount = 0;
    const dtStatus straight = query.findStraightPath(startPoint.data(), endPoint.data(), state->polygons.data(), polygonCount, state->points.data(), state->pointFlags.data(), state->pointPolygons.data(), &pointCount, static_cast<int>(pointRoom));
    if (dtStatusFailed(straight)) {
        path.status = NavMesh3D::Path::Status::Outside;
        return path;
    }
    if (dtStatusDetail(straight, DT_BUFFER_TOO_SMALL)) {
        path.status = NavMesh3D::Path::Status::Partial;
    }

    path.points.reserve(static_cast<std::size_t>(pointCount));
    path.links.reserve(static_cast<std::size_t>(pointCount));
    for (int index = 0; index < pointCount; ++index) {
        const auto item = static_cast<std::size_t>(index);
        path.points.push_back(DetourVector::toVec3(&state->points[item * 3]));
        std::uint32_t link = 0;
        if ((state->pointFlags[item] & DT_STRAIGHTPATH_OFFMESH_CONNECTION) != 0) {
            const dtOffMeshConnection* connection = state->mesh->getOffMeshConnectionByRef(state->pointPolygons[item]);
            link = connection != nullptr ? connection->userId : 0;
        }
        path.links.push_back(link);
        if (index > 0) {
            path.length += math::Vec3::distance(path.points[item - 1], path.points[item]);
        }
    }

    return path;
}

std::optional<NavRayHit3D> NavMeshBackend3D::raycast(math::Vec3 start, math::Vec3 end, const NavMesh3D::QueryOptions& options) const {
    const std::optional<NavMesh3D::Location> from = findNearest(start, options);
    if (!from) {
        return NavRayHit3D{.hit = {.point = start}};
    }

    dtNavMeshQuery& query = state->getQuery(options.maxNodes);
    const AreaFilter filter(options.filter != nullptr ? *options.filter : NavQueryFilter3D{});
    const std::array<float, 3> startPoint = DetourVector::of(from->position);
    const std::array<float, 3> endPoint = DetourVector::of(end);
    const std::size_t polygonRoom = getPolygonRoom(options);
    state->polygons.resize(polygonRoom);
    dtRaycastHit hit{};
    hit.path = state->polygons.data();
    hit.maxPath = static_cast<int>(polygonRoom);
    if (dtStatusFailed(query.raycast(from->polygon, startPoint.data(), endPoint.data(), &filter, 0, &hit))) {
        return NavRayHit3D{.hit = {.point = from->position}, .polygon = from->polygon};
    }

    if (hit.t == FLT_MAX) {
        return std::nullopt;
    }

    NavRayHit3D result{.hit = {.point = math::Vec3::lerp(from->position, end, hit.t), .normal = DetourVector::toVec3(hit.hitNormal), .fraction = hit.t}, .polygon = from->polygon};

    // The ray runs on the ground, so its stop takes the height of the polygon it stopped in.
    if (hit.pathCount > 0) {
        result.polygon = hit.path[hit.pathCount - 1];
        std::array<float, 3> point = DetourVector::of(result.hit.point);
        float height = 0.0F;
        if (dtStatusSucceed(query.getPolyHeight(result.polygon, point.data(), &height))) {
            result.hit.point.y = height;
        }
    }

    result.hit.distance = math::Vec3::distance(from->position, result.hit.point);
    return result;
}

std::optional<NavMesh3D::Location> NavMeshBackend3D::moveAlongSurface(math::Vec3 start, math::Vec3 end, const NavMesh3D::QueryOptions& options) const {
    const std::optional<NavMesh3D::Location> from = findNearest(start, options);
    if (!from) {
        return std::nullopt;
    }

    dtNavMeshQuery& query = state->getQuery(options.maxNodes);
    const AreaFilter filter(options.filter != nullptr ? *options.filter : NavQueryFilter3D{});
    const std::array<float, 3> startPoint = DetourVector::of(from->position);
    const std::array<float, 3> endPoint = DetourVector::of(end);
    std::array<float, 3> reached{};
    const std::size_t polygonRoom = getPolygonRoom(options);
    state->polygons.resize(polygonRoom);
    int visited = 0;
    if (dtStatusFailed(query.moveAlongSurface(from->polygon, startPoint.data(), endPoint.data(), &filter, reached.data(), state->polygons.data(), &visited, static_cast<int>(polygonRoom))) || visited == 0) {
        return std::nullopt;
    }

    const dtPolyRef polygon = state->polygons[static_cast<std::size_t>(visited) - 1];
    float height = reached[1];
    if (dtStatusSucceed(query.getPolyHeight(polygon, reached.data(), &height))) {
        reached[1] = height;
    }

    return state->locate(polygon, reached);
}

std::optional<NavMesh3D::WallHit> NavMeshBackend3D::findDistanceToWall(math::Vec3 point, float radius, const NavMesh3D::QueryOptions& options) const {
    const std::optional<NavMesh3D::Location> from = findNearest(point, options);
    if (!from) {
        return std::nullopt;
    }

    dtNavMeshQuery& query = state->getQuery(options.maxNodes);
    const AreaFilter filter(options.filter != nullptr ? *options.filter : NavQueryFilter3D{});
    const std::array<float, 3> center = DetourVector::of(from->position);
    float distance = 0.0F;
    std::array<float, 3> position{};
    std::array<float, 3> normal{};
    if (dtStatusFailed(query.findDistanceToWall(from->polygon, center.data(), radius, &filter, &distance, position.data(), normal.data())) || distance >= radius) {
        return std::nullopt;
    }

    // A point on the wall itself has no direction from it, for which Detour divides by zero.
    return NavMesh3D::WallHit{.distance = distance, .position = DetourVector::toVec3(position.data()), .normal = distance > 0.0F ? DetourVector::toVec3(normal.data()) : math::Vec3{}};
}

std::optional<NavMesh3D::Location> NavMeshBackend3D::findRandomPoint(math::Random& random, const NavMesh3D::QueryOptions& options) const {
    const dtNavMeshQuery& query = state->getQuery(options.maxNodes);
    const AreaFilter filter(options.filter != nullptr ? *options.filter : NavQueryFilter3D{});
    const std::optional<RandomPoints::Point> point = RandomPoints::onMesh(*state->mesh, query, filter, random);
    if (!point) {
        return std::nullopt;
    }

    return state->locate(point->polygon, point->position);
}

std::optional<NavMesh3D::Location> NavMeshBackend3D::findRandomPointAround(math::Vec3 center, float radius, math::Random& random, const NavMesh3D::QueryOptions& options) const {
    const std::optional<NavMesh3D::Location> from = findNearest(center, options);
    if (!from) {
        return std::nullopt;
    }

    const dtNavMeshQuery& query = state->getQuery(options.maxNodes);
    const AreaFilter filter(options.filter != nullptr ? *options.filter : NavQueryFilter3D{});
    const std::optional<RandomPoints::Point> point = RandomPoints::around(*state->mesh, query, filter, from->polygon, DetourVector::of(from->position), radius, random, state->randomBuffers);
    if (!point) {
        return std::nullopt;
    }

    return state->locate(point->polygon, point->position);
}

std::uint32_t NavMeshBackend3D::addObstacle(const NavObstacle3D& obstacle) {
    const std::uint32_t id = state->nextObstacle++;
    state->obstacles.emplace(id, obstacle);
    state->markColumns(state->getObstacleBounds(obstacle));
    return id;
}

void NavMeshBackend3D::setObstacle(std::uint32_t id, const NavObstacle3D& obstacle) {
    const auto found = state->obstacles.find(id);
    state->markColumns(state->getObstacleBounds(found->second));
    found->second = obstacle;
    state->markColumns(state->getObstacleBounds(obstacle));
}

bool NavMeshBackend3D::removeObstacle(std::uint32_t id) {
    const auto found = state->obstacles.find(id);
    if (found == state->obstacles.end()) {
        return false;
    }

    state->markColumns(state->getObstacleBounds(found->second));
    state->obstacles.erase(found);
    return true;
}

std::optional<NavObstacle3D> NavMeshBackend3D::getObstacle(std::uint32_t id) const {
    const auto found = state->obstacles.find(id);
    return found != state->obstacles.end() ? std::optional(found->second) : std::nullopt;
}

std::size_t NavMeshBackend3D::getObstacleCount() const noexcept {
    return state->obstacles.size();
}

std::uint32_t NavMeshBackend3D::addLink(const NavLink3D& link) {
    const std::uint32_t id = state->nextLink++;
    state->links.emplace(id, MeshLink{.id = id, .link = link, .area = state->getArea(link.area)});
    state->markLinkColumn(link);
    return id;
}

bool NavMeshBackend3D::removeLink(std::uint32_t id) {
    const auto found = state->links.find(id);
    if (found == state->links.end()) {
        return false;
    }

    state->markLinkColumn(found->second.link);
    state->links.erase(found);
    return true;
}

std::optional<NavLink3D> NavMeshBackend3D::getLink(std::uint32_t id) const {
    const auto found = state->links.find(id);
    return found != state->links.end() ? std::optional(found->second.link) : std::nullopt;
}

std::size_t NavMeshBackend3D::getLinkCount() const noexcept {
    return state->links.size();
}

void NavMeshBackend3D::rebuild(std::shared_ptr<const SourceGeometry3D> source, const math::Box3D& area) {
    state->markColumns(area, std::move(source));
}

void NavMeshBackend3D::update(core::JobSystem* jobs) {
    const std::vector<std::size_t> dirty = std::exchange(state->dirtyColumns, {});
    for (const std::size_t index : dirty) {
        NavMeshState::Column& column = state->columns[index];
        if (!column.dirty) {
            continue;
        }
        if (column.building) {
            state->dirtyColumns.push_back(index);
            continue;
        }

        NavMeshState::Work work = state->prepare(index);
        if (jobs == nullptr) {
            core::JobSystem::Result<NavMeshState::Built> result;
            try {
                result.value.emplace(NavMeshState::buildColumn(state->settings, state->grid, std::move(work)));
            } catch (const std::exception& exception) {
                result.error = core::ExceptionText::describe(exception);
            }
            state->finish(index, std::move(result));
            continue;
        }

        // clang-format off
        jobs->run([settings = state->settings, grid = state->grid, work = std::move(work)]() mutable {
            return NavMeshState::buildColumn(settings, grid, std::move(work));
        }, [weak = std::weak_ptr<NavMeshState>(state), index](core::JobSystem::Result<NavMeshState::Built> result) {
            if (const std::shared_ptr<NavMeshState> owner = weak.lock()) {
                owner->finish(index, std::move(result));
            }
        });
        // clang-format on
    }
}

void NavMeshBackend3D::whenUpToDate(std::function<void(std::string)> callback, core::Lifetime owner) {
    if (state->pending == 0) {
        callback({});
        return;
    }

    state->waiters.push_back({.callback = std::move(callback), .owner = std::move(owner)});
}

std::size_t NavMeshBackend3D::getPendingTileCount() const noexcept {
    return state->pending;
}

bool NavMeshBackend3D::isUpToDate() const noexcept {
    return state->pending == 0;
}

NavMesh3D::Triangles NavMeshBackend3D::getTriangles() const {
    NavMesh3D::Triangles triangles;
    const dtNavMesh& detour = *state->mesh;
    for (int index = 0; index < detour.getMaxTiles(); ++index) {
        const dtMeshTile* tile = detour.getTile(index);
        if (tile->header == nullptr) {
            continue;
        }

        for (int polygon = 0; polygon < tile->header->polyCount; ++polygon) {
            const dtPoly& poly = tile->polys[polygon];
            if (poly.getType() == DT_POLYTYPE_OFFMESH_CONNECTION) {
                continue;
            }

            // Each detail triangle names the corners of its polygon first and then the detail vertices of the polygon.
            const dtPolyDetail& detail = tile->detailMeshes[polygon];
            for (int triangle = 0; triangle < detail.triCount; ++triangle) {
                const unsigned char* corners = &tile->detailTris[(detail.triBase + static_cast<unsigned int>(triangle)) * 4];
                for (int corner = 0; corner < 3; ++corner) {
                    const unsigned char vertex = corners[corner];
                    const float* point = vertex < poly.vertCount ? &tile->verts[poly.verts[vertex] * 3] : &tile->detailVerts[(detail.vertBase + vertex - poly.vertCount) * 3];
                    triangles.corners.push_back(DetourVector::toVec3(point));
                }
                triangles.areas.push_back(poly.getArea());
            }
        }
    }

    return triangles;
}

void NavMeshBackend3D::debugDraw(const debug::DebugDrawClient& target) const {
    const dtNavMesh& detour = *state->mesh;
    const math::Vec3 lift{0.0F, NavigationDrawing3D::kLift, 0.0F};
    for (int index = 0; index < detour.getMaxTiles(); ++index) {
        const dtMeshTile* tile = detour.getTile(index);
        if (tile->header == nullptr) {
            continue;
        }

        for (int polygon = 0; polygon < tile->header->polyCount; ++polygon) {
            const dtPoly& poly = tile->polys[polygon];
            if (poly.getType() == DT_POLYTYPE_OFFMESH_CONNECTION) {
                continue;
            }

            // An edge without a neighbor is a wall, an edge that leads to another tile is a tile edge, and an inner edge draws once from the polygon that comes first.
            for (int edge = 0; edge < poly.vertCount; ++edge) {
                const unsigned short neighbor = poly.neis[edge];
                const bool wall = neighbor == 0;
                const bool tileEdge = (neighbor & DT_EXT_LINK) != 0;
                if (!wall && !tileEdge && neighbor - 1 < polygon) {
                    continue;
                }

                const math::Vec3 from = DetourVector::toVec3(&tile->verts[poly.verts[edge] * 3]) + lift;
                const math::Vec3 to = DetourVector::toVec3(&tile->verts[poly.verts[(edge + 1) % poly.vertCount] * 3]) + lift;
                if (wall) {
                    target.drawLine(from, to, NavigationDrawing3D::kThick, NavigationDrawing3D::kWall);
                } else if (tileEdge) {
                    target.drawLine(from, to, NavigationDrawing3D::kRegular, NavigationDrawing3D::kTileEdge);
                } else {
                    target.drawLine(from, to, NavigationDrawing3D::kThin, NavigationDrawing3D::getAreaColor(poly.getArea()));
                }
            }
        }
    }

    for (const auto& [id, held] : state->links) {
        const NavLink3D& link = held.link;
        const float height = link.kind == NavLink3D::Kind::Ladder ? 0.0F : std::max(0.5F, (link.end - link.start).getLength() * 0.25F);
        NavigationDrawing3D::drawGroundCircle(target, link.start + lift, link.radius, NavigationDrawing3D::kThin, NavigationDrawing3D::kLink);
        NavigationDrawing3D::drawGroundCircle(target, link.end + lift, link.radius, NavigationDrawing3D::kThin, NavigationDrawing3D::kLink);
        NavigationDrawing3D::drawArc(target, link.start + lift, link.end + lift, height, true, NavigationDrawing3D::kRegular, NavigationDrawing3D::kLink);
        if (link.bidirectional) {
            NavigationDrawing3D::drawArc(target, link.end + lift, link.start + lift, height, true, NavigationDrawing3D::kRegular, NavigationDrawing3D::kLink);
        }
    }

    for (const auto& [id, obstacle] : state->obstacles) {
        if (obstacle.shape == NavObstacle3D::Shape::Cylinder) {
            NavigationDrawing3D::drawCylinder(target, obstacle.position, obstacle.radius, obstacle.height, NavigationDrawing3D::kRegular, NavigationDrawing3D::kObstacle);
            continue;
        }

        NavigationDrawing3D::drawBox(target, obstacle.position, obstacle.halfExtents, obstacle.yaw, NavigationDrawing3D::kRegular, NavigationDrawing3D::kObstacle);
    }
}

std::unique_ptr<navigation3d::CrowdBackend3D> NavMeshBackend3D::createCrowd(const Crowd3D::Options& options) const {
    return std::make_unique<CrowdBackend3D>(state, options);
}

} // namespace haylen::navigation3d::recast
