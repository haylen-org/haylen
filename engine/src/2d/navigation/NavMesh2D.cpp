#include "haylen/2d/navigation/NavMesh2D.hpp"

#include <array>
#include <cmath>
#include <exception>
#include <stdexcept>
#include <string>
#include <utility>

#include "2d/navigation/NavigationDrawing2D.hpp"
#include "2d/navigation/delaunay/NavMeshState2D.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/math/Geometry2D.hpp"

namespace haylen::navigation2d {

const NavMesh2D::QueryOptions NavMesh2D::kDefaultQuery{};

NavMesh2D::NavMesh2D(std::unique_ptr<State> value) : state(std::move(value)) {}

NavMesh2D::NavMesh2D(NavMesh2D&& other) noexcept = default;
NavMesh2D& NavMesh2D::operator=(NavMesh2D&& other) noexcept = default;
NavMesh2D::~NavMesh2D() = default;

NavMesh2D NavMesh2D::build(const SourceGeometry2D& source, const NavMeshSettings2D& settings) {
    return NavMesh2D(State::bake(source, settings));
}

void NavMesh2D::buildAsync(core::JobSystem& jobs, std::shared_ptr<const SourceGeometry2D> source, const NavMeshSettings2D& settings, BuildCallback callback) {
    State::bakeAsync(jobs, std::move(source), settings, std::move(callback));
}

std::vector<std::uint8_t> NavMesh2D::encode() const {
    return NavMeshFile2D::encode(state->getContents());
}

NavMesh2D NavMesh2D::decode(std::span<const std::uint8_t> bytes, std::string_view file) {
    return NavMesh2D(State::make(NavMeshFile2D::decode(bytes, file)));
}

const NavMeshSettings2D& NavMesh2D::getSettings() const noexcept {
    return state->settings;
}

const math::Rect2D& NavMesh2D::getBounds() const noexcept {
    return state->grid.bounds;
}

std::size_t NavMesh2D::getTileCount() const noexcept {
    return state->tiles.size();
}

std::size_t NavMesh2D::getPolygonCount() const noexcept {
    std::size_t count = 0;
    for (const NavTile2D::Mesh& mesh : state->meshes) {
        count += mesh.triangles.size();
    }

    return count;
}

const std::vector<std::string>& NavMesh2D::getAreas() const noexcept {
    return state->areas;
}

std::uint8_t NavMesh2D::getArea(std::string_view name) const {
    return state->getArea(name);
}

std::optional<NavMesh2D::Location> NavMesh2D::findNearest(math::Vec2 point, const QueryOptions& options) const {
    return state->query.findNearest(state->getGraph(), point, options);
}

NavMesh2D::Path NavMesh2D::findPath(math::Vec2 start, math::Vec2 goal, const QueryOptions& options) const {
    if (!std::isfinite(options.radius) || options.radius < 0.0F) {
        throw std::invalid_argument("The radius of a path search must be a finite number of at least zero.");
    }
    if (options.maxPolygons == 0 || options.maxPoints < 2) {
        throw std::invalid_argument("A path search keeps at least 1 polygon and 2 points.");
    }

    Path path;
    state->query.findPath(state->getGraph(), start, goal, options, path);
    return path;
}

std::optional<NavRayHit2D> NavMesh2D::raycast(math::Vec2 start, math::Vec2 end, const QueryOptions& options) const {
    return state->query.raycast(state->getGraph(), start, end, options);
}

std::optional<NavMesh2D::Location> NavMesh2D::moveAlongSurface(math::Vec2 start, math::Vec2 end, const QueryOptions& options) const {
    return state->query.moveAlongSurface(state->getGraph(), start, end, options);
}

std::optional<NavMesh2D::WallHit> NavMesh2D::findDistanceToWall(math::Vec2 point, float radius, const QueryOptions& options) const {
    if (!std::isfinite(radius) || radius <= 0.0F) {
        throw std::invalid_argument("The radius of a search for walls must be a finite number above zero.");
    }

    return state->query.findDistanceToWall(state->getGraph(), point, radius, options);
}

std::optional<NavMesh2D::Location> NavMesh2D::findRandomPoint(math::Random& random, const QueryOptions& options) const {
    return state->query.findRandomPoint(state->getGraph(), random, options);
}

std::optional<NavMesh2D::Location> NavMesh2D::findRandomPointAround(math::Vec2 center, float radius, math::Random& random, const QueryOptions& options) const {
    if (!std::isfinite(radius) || radius <= 0.0F) {
        throw std::invalid_argument("The radius of a random point around a center must be a finite number above zero.");
    }

    return state->query.findRandomPointAround(state->getGraph(), center, radius, random, options);
}

std::uint32_t NavMesh2D::addObstacle(const NavObstacle2D& obstacle) {
    State::requireObstacle(obstacle);
    if (state->obstacles.size() >= state->settings.maxObstacles) {
        throw std::invalid_argument("The navigation mesh holds at most " + std::to_string(state->settings.maxObstacles) + " obstacles, the \"maxObstacles\" of its settings.");
    }

    const std::uint32_t id = state->nextObstacle++;
    state->obstacles.emplace(id, obstacle);
    state->markTiles(math::Geometry2D::bounds(State::getOutline(obstacle)));
    return id;
}

void NavMesh2D::setObstacle(std::uint32_t id, const NavObstacle2D& obstacle) {
    State::requireObstacle(obstacle);
    const auto found = state->obstacles.find(id);
    if (found == state->obstacles.end()) {
        throw std::invalid_argument("The navigation mesh has no obstacle " + std::to_string(id) + ".");
    }

    state->markTiles(math::Geometry2D::bounds(State::getOutline(found->second)));
    found->second = obstacle;
    state->markTiles(math::Geometry2D::bounds(State::getOutline(obstacle)));
}

bool NavMesh2D::removeObstacle(std::uint32_t id) {
    const auto found = state->obstacles.find(id);
    if (found == state->obstacles.end()) {
        return false;
    }

    state->markTiles(math::Geometry2D::bounds(State::getOutline(found->second)));
    state->obstacles.erase(found);
    return true;
}

std::optional<NavObstacle2D> NavMesh2D::getObstacle(std::uint32_t id) const {
    const auto found = state->obstacles.find(id);
    if (found == state->obstacles.end()) {
        return std::nullopt;
    }

    return found->second;
}

std::size_t NavMesh2D::getObstacleCount() const noexcept {
    return state->obstacles.size();
}

std::uint32_t NavMesh2D::addLink(const NavLink2D& link) {
    SourceGeometry2D::requireLink(link);
    const std::uint8_t area = state->getArea(link.area);
    const std::uint32_t id = state->nextLink++;
    state->links.emplace(id, MeshLink2D{.id = id, .link = link, .area = area});
    state->linksChanged = true;
    return id;
}

bool NavMesh2D::removeLink(std::uint32_t id) {
    if (state->links.erase(id) == 0) {
        return false;
    }

    state->linksChanged = true;
    return true;
}

std::optional<NavLink2D> NavMesh2D::getLink(std::uint32_t id) const {
    const auto found = state->links.find(id);
    if (found == state->links.end()) {
        return std::nullopt;
    }

    return found->second.link;
}

std::size_t NavMesh2D::getLinkCount() const noexcept {
    return state->links.size();
}

void NavMesh2D::rebuild(std::shared_ptr<const SourceGeometry2D> source, const math::Rect2D& area) {
    const math::Rect2D& bounds = state->grid.bounds;
    const math::Rect2D covered = math::Rect2D::fromMinMax(bounds.getMin(), bounds.getMin() + math::Vec2{static_cast<float>(state->grid.columns), static_cast<float>(state->grid.rows)} * state->grid.tileSize);
    if (!(area.width >= 0.0F) || !(area.height >= 0.0F) || !covered.intersects(area)) {
        throw std::invalid_argument("The area of a rebuild must touch the bounds that the navigation mesh was built for.");
    }

    state->markTiles(area, std::move(source));
}

void NavMesh2D::update(core::JobSystem* jobs) {
    if (state->linksChanged) {
        state->linksChanged = false;
        state->stale = true;
        if (state->pending == 0) {
            state->notify({});
        }
    }

    const std::vector<std::size_t> dirty = std::exchange(state->dirtyTiles, {});
    for (const std::size_t index : dirty) {
        State::Tile& tile = state->tiles[index];
        if (!tile.dirty) {
            continue;
        }
        if (tile.building) {
            state->dirtyTiles.push_back(index);
            continue;
        }

        State::Work work = state->prepare(index);
        if (jobs == nullptr) {
            core::JobSystem::Result<State::Built> result;
            try {
                result.value.emplace(State::buildTile(std::move(work)));
            } catch (const std::exception& exception) {
                result.error = exception.what();
            }
            state->finish(index, std::move(result));
            continue;
        }

        // clang-format off
        jobs->run([work = std::move(work)]() mutable {
            return State::buildTile(std::move(work));
        }, [weak = std::weak_ptr<State>(state), index](core::JobSystem::Result<State::Built> result) {
            if (const std::shared_ptr<State> owner = weak.lock()) {
                owner->finish(index, std::move(result));
            }
        });
        // clang-format on
    }
}

void NavMesh2D::whenUpToDate(std::function<void(std::string)> callback) {
    if (isUpToDate()) {
        callback({});
        return;
    }

    state->waiters.push_back(std::move(callback));
}

bool NavMesh2D::isUpToDate() const noexcept {
    return state->pending == 0 && !state->linksChanged;
}

std::size_t NavMesh2D::getPendingTileCount() const noexcept {
    return state->pending;
}

NavMesh2D::Triangles NavMesh2D::getTriangles() const {
    Triangles triangles;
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

void NavMesh2D::debugDraw(const debug::DebugDrawClient& target) const {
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

} // namespace haylen::navigation2d
