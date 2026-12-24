#include "2d/navigation/delaunay/NavMeshBackend2D.hpp"

#include <array>
#include <exception>
#include <utility>

#include "2d/navigation/NavigationDrawing2D.hpp"
#include "2d/navigation/delaunay/CrowdBackend2D.hpp"
#include "2d/navigation/delaunay/NavMeshFile2D.hpp"
#include "2d/navigation/delaunay/NavMeshState2D.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/math/Geometry2D.hpp"

namespace haylen::navigation2d::delaunay {

NavMeshBackend2D::NavMeshBackend2D(std::shared_ptr<NavMeshState2D> value) : state(std::move(value)) {}

NavMeshBackend2D::~NavMeshBackend2D() = default;

std::vector<std::uint8_t> NavMeshBackend2D::encode() const {
    return NavMeshFile2D::encode(state->getContents());
}

const NavMeshSettings2D& NavMeshBackend2D::getSettings() const noexcept {
    return state->settings;
}

const math::Rect2D& NavMeshBackend2D::getBounds() const noexcept {
    return state->grid.bounds;
}

std::size_t NavMeshBackend2D::getTileCount() const noexcept {
    return state->tiles.size();
}

std::size_t NavMeshBackend2D::getPolygonCount() const noexcept {
    std::size_t count = 0;
    for (const NavTile2D::Mesh& mesh : state->meshes) {
        count += mesh.triangles.size();
    }

    return count;
}

const std::vector<std::string>& NavMeshBackend2D::getAreas() const noexcept {
    return state->areas;
}

std::optional<NavMesh2D::Location> NavMeshBackend2D::findNearest(math::Vec2 point, const NavMesh2D::QueryOptions& options) const {
    return state->query.findNearest(state->getGraph(), point, options);
}

NavMesh2D::Path NavMeshBackend2D::findPath(math::Vec2 start, math::Vec2 goal, const NavMesh2D::QueryOptions& options) const {
    NavMesh2D::Path path;
    state->query.findPath(state->getGraph(), start, goal, options, path);
    return path;
}

std::optional<NavRayHit2D> NavMeshBackend2D::raycast(math::Vec2 start, math::Vec2 end, const NavMesh2D::QueryOptions& options) const {
    return state->query.raycast(state->getGraph(), start, end, options);
}

std::optional<NavMesh2D::Location> NavMeshBackend2D::moveAlongSurface(math::Vec2 start, math::Vec2 end, const NavMesh2D::QueryOptions& options) const {
    return state->query.moveAlongSurface(state->getGraph(), start, end, options);
}

std::optional<NavMesh2D::WallHit> NavMeshBackend2D::findDistanceToWall(math::Vec2 point, float radius, const NavMesh2D::QueryOptions& options) const {
    return state->query.findDistanceToWall(state->getGraph(), point, radius, options);
}

std::optional<NavMesh2D::Location> NavMeshBackend2D::findRandomPoint(math::Random& random, const NavMesh2D::QueryOptions& options) const {
    return state->query.findRandomPoint(state->getGraph(), random, options);
}

std::optional<NavMesh2D::Location> NavMeshBackend2D::findRandomPointAround(math::Vec2 center, float radius, math::Random& random, const NavMesh2D::QueryOptions& options) const {
    return state->query.findRandomPointAround(state->getGraph(), center, radius, random, options);
}

std::uint32_t NavMeshBackend2D::addObstacle(const NavObstacle2D& obstacle) {
    const std::uint32_t id = state->nextObstacle++;
    state->obstacles.emplace(id, obstacle);
    state->markTiles(math::Geometry2D::bounds(NavMeshState2D::getOutline(obstacle)));
    return id;
}

void NavMeshBackend2D::setObstacle(std::uint32_t id, const NavObstacle2D& obstacle) {
    NavObstacle2D& stored = state->obstacles.at(id);
    state->markTiles(math::Geometry2D::bounds(NavMeshState2D::getOutline(stored)));
    stored = obstacle;
    state->markTiles(math::Geometry2D::bounds(NavMeshState2D::getOutline(obstacle)));
}

bool NavMeshBackend2D::removeObstacle(std::uint32_t id) {
    const auto found = state->obstacles.find(id);
    if (found == state->obstacles.end()) {
        return false;
    }

    state->markTiles(math::Geometry2D::bounds(NavMeshState2D::getOutline(found->second)));
    state->obstacles.erase(found);
    return true;
}

std::optional<NavObstacle2D> NavMeshBackend2D::getObstacle(std::uint32_t id) const {
    const auto found = state->obstacles.find(id);
    if (found == state->obstacles.end()) {
        return std::nullopt;
    }

    return found->second;
}

std::size_t NavMeshBackend2D::getObstacleCount() const noexcept {
    return state->obstacles.size();
}

std::uint32_t NavMeshBackend2D::addLink(const NavLink2D& link) {
    const std::uint8_t area = state->getArea(link.area);
    const std::uint32_t id = state->nextLink++;
    state->links.emplace(id, MeshLink2D{.id = id, .link = link, .area = area});
    state->linksChanged = true;
    return id;
}

bool NavMeshBackend2D::removeLink(std::uint32_t id) {
    if (state->links.erase(id) == 0) {
        return false;
    }

    state->linksChanged = true;
    return true;
}

std::optional<NavLink2D> NavMeshBackend2D::getLink(std::uint32_t id) const {
    const auto found = state->links.find(id);
    if (found == state->links.end()) {
        return std::nullopt;
    }

    return found->second.link;
}

std::size_t NavMeshBackend2D::getLinkCount() const noexcept {
    return state->links.size();
}

void NavMeshBackend2D::rebuild(std::shared_ptr<const SourceGeometry2D> source, const math::Rect2D& area) {
    state->markTiles(area, std::move(source));
}

void NavMeshBackend2D::update(core::JobSystem* jobs) {
    if (state->linksChanged) {
        state->linksChanged = false;
        state->stale = true;
        if (state->pending == 0) {
            state->notify({});
        }
    }

    const std::vector<std::size_t> dirty = std::exchange(state->dirtyTiles, {});
    for (const std::size_t index : dirty) {
        NavMeshState2D::Tile& tile = state->tiles[index];
        if (!tile.dirty) {
            continue;
        }
        if (tile.building) {
            state->dirtyTiles.push_back(index);
            continue;
        }

        NavMeshState2D::Work work = state->prepare(index);
        if (jobs == nullptr) {
            core::JobSystem::Result<NavMeshState2D::Built> result;
            try {
                result.value.emplace(NavMeshState2D::buildTile(std::move(work)));
            } catch (const std::exception& exception) {
                result.error = core::ExceptionText::describe(exception);
            }
            state->finish(index, std::move(result));
            continue;
        }

        // clang-format off
        jobs->run([work = std::move(work)]() mutable {
            return NavMeshState2D::buildTile(std::move(work));
        }, [weak = std::weak_ptr<NavMeshState2D>(state), index](core::JobSystem::Result<NavMeshState2D::Built> result) {
            if (const std::shared_ptr<NavMeshState2D> owner = weak.lock()) {
                owner->finish(index, std::move(result));
            }
        });
        // clang-format on
    }
}

void NavMeshBackend2D::whenUpToDate(std::function<void(std::string)> callback, core::Lifetime owner) {
    if (isUpToDate()) {
        callback({});
        return;
    }

    state->waiters.push_back({.callback = std::move(callback), .owner = std::move(owner)});
}

std::size_t NavMeshBackend2D::getPendingTileCount() const noexcept {
    return state->pending;
}

bool NavMeshBackend2D::isUpToDate() const noexcept {
    return state->pending == 0 && !state->linksChanged;
}

NavMesh2D::Triangles NavMeshBackend2D::getTriangles() const {
    NavMesh2D::Triangles triangles;
    for (const NavTile2D::Mesh& mesh : state->meshes) {
        for (const NavTile2D::Triangle& triangle : mesh.triangles) {
            for (const std::uint32_t vertex : triangle.vertices) {
                triangles.corners.push_back(mesh.vertices[vertex]);
            }
            triangles.areas.push_back(triangle.area);
        }
    }

    return triangles;
}

void NavMeshBackend2D::debugDraw(const debug::DebugDrawClient& target) const {
    const NavGraph2D& graph = state->getGraph();
    for (const NavGraph2D::Node& node : graph.getNodes()) {
        NavigationDrawing2D::drawOutline(target, node.corners, NavigationDrawing2D::kThin, NavigationDrawing2D::kEdge);
    }
    for (const math::Segment2D& wall : graph.getWalls()) {
        NavigationDrawing2D::drawLine(target, wall.start, wall.end, NavigationDrawing2D::kRegular, NavigationDrawing2D::kWall);
    }

    for (std::size_t tile = 0; tile < state->tiles.size(); ++tile) {
        const math::Vec2 min = state->grid.getTileMin(tile);
        const math::Vec2 max = state->grid.getTileMax(tile);
        const std::array<math::Vec2, 4> corners{min, math::Vec2{max.x, min.y}, max, math::Vec2{min.x, max.y}};
        NavigationDrawing2D::drawOutline(target, corners, NavigationDrawing2D::kThin, NavigationDrawing2D::kTileEdge);
    }

    for (const auto& [id, entry] : state->links) {
        NavigationDrawing2D::drawArrow(target, entry.link.start, entry.link.end, NavigationDrawing2D::kRegular, NavigationDrawing2D::kLink);
        if (entry.link.bidirectional) {
            NavigationDrawing2D::drawArrow(target, entry.link.end, entry.link.start, NavigationDrawing2D::kRegular, NavigationDrawing2D::kLink);
        }
    }

    for (const auto& [id, obstacle] : state->obstacles) {
        if (obstacle.shape == NavObstacle2D::Shape::Circle) {
            NavigationDrawing2D::drawRing(target, obstacle.position, obstacle.radius, NavigationDrawing2D::kRegular, NavigationDrawing2D::kObstacle);
            continue;
        }

        if (obstacle.shape == NavObstacle2D::Shape::Box) {
            std::array<math::Vec2, 4> corners{math::Vec2{-1.0F, -1.0F}, math::Vec2{1.0F, -1.0F}, math::Vec2{1.0F, 1.0F}, math::Vec2{-1.0F, 1.0F}};
            for (math::Vec2& corner : corners) {
                corner = obstacle.position + (corner * obstacle.halfExtents).rotated(obstacle.rotation);
            }
            NavigationDrawing2D::drawOutline(target, corners, NavigationDrawing2D::kRegular, NavigationDrawing2D::kObstacle);
            continue;
        }

        for (std::size_t index = 0; index < obstacle.points.size(); ++index) {
            const math::Vec2 from = obstacle.position + obstacle.points[index].rotated(obstacle.rotation);
            const math::Vec2 to = obstacle.position + obstacle.points[(index + 1) % obstacle.points.size()].rotated(obstacle.rotation);
            NavigationDrawing2D::drawLine(target, from, to, NavigationDrawing2D::kRegular, NavigationDrawing2D::kObstacle);
        }
    }
}

std::unique_ptr<navigation2d::CrowdBackend2D> NavMeshBackend2D::createCrowd(const Crowd2D::Options& options) const {
    return std::make_unique<CrowdBackend2D>(state, options);
}

} // namespace haylen::navigation2d::delaunay
