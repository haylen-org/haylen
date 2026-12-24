#include "haylen/2d/navigation/NavMesh2D.hpp"

#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/2d/navigation/Backend2D.hpp"
#include "haylen/2d/navigation/NavMesh2DClient.hpp"
#include "haylen/2d/navigation/NavMeshBackend2D.hpp"
#include "haylen/core/ContractCapabilities.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/TypeBuilder.hpp"

namespace haylen::navigation2d {

const NavMesh2D::QueryOptions NavMesh2D::kDefaultQuery{};

void NavMesh2D::describe(core::TypeBuilder<NavMesh2D>& type) {
    // clang-format off
    type.name("NavMesh2D")
        .property<&NavMesh2D::getTileCount>("tileCount", {.flags = {.inspect = true}})
        .property<&NavMesh2D::getPolygonCount>("polygonCount", {.flags = {.inspect = true}})
        .property<&NavMesh2D::getObstacleCount>("obstacleCount", {.flags = {.inspect = true}})
        .property<&NavMesh2D::getLinkCount>("linkCount", {.flags = {.inspect = true}})
        .property<&NavMesh2D::getPendingTileCount>("pendingTiles", {.flags = {.inspect = true}})
        .property<&NavMesh2D::isUpToDate>("upToDate", {.flags = {.inspect = true}});
    // clang-format on
}

NavMesh2D::NavMesh2D(std::unique_ptr<NavMeshBackend2D> value) : backend(std::move(value)) {
    if (backend == nullptr) {
        throw std::invalid_argument("A navigation mesh needs the part that its backend made for it.");
    }

    capabilities = backend->getCapabilities();
}

NavMesh2D::NavMesh2D(NavMesh2D&& other) noexcept = default;
NavMesh2D& NavMesh2D::operator=(NavMesh2D&& other) noexcept = default;
NavMesh2D::~NavMesh2D() = default;

NavMesh2D NavMesh2D::build(const Backend2D& backend, const SourceGeometry2D& source, const NavMeshSettings2D& settings) {
    requireBake(backend, source, settings);
    return NavMesh2D(backend.bake(source, settings));
}

void NavMesh2D::buildAsync(core::JobSystem& jobs, const Backend2D& backend, std::shared_ptr<const SourceGeometry2D> source, const NavMeshSettings2D& settings, BuildCallback callback, core::Lifetime owner) {
    requireBake(backend, *source, settings);

    // clang-format off
    backend.bakeAsync(jobs, std::move(source), settings, [callback = std::move(callback)](core::Result<std::unique_ptr<NavMeshBackend2D>> baked) {
        callback(baked.isOk() ? core::Result<NavMesh2D>(NavMesh2D(std::move(baked).getValue())) : core::Result<NavMesh2D>(std::move(baked).getFailure()));
    }, std::move(owner));
    // clang-format on
}

void NavMesh2D::requireBake(const Backend2D& backend, const SourceGeometry2D& source, const NavMeshSettings2D& settings) {
    settings.validate();
    if (source.isEmpty()) {
        throw std::invalid_argument("The geometry of a navigation mesh holds no polygons, so there is nothing to build.");
    }

    const NavigationCapabilities2D offered = backend.getCapabilities();
    backend.requireCapability(offered.links || source.getLinks().empty(), NavMesh2DClient::kWithoutLinks);
}

void NavMesh2D::requireCapability(bool named, std::string_view lacks) const {
    core::ContractCapabilities::require(named, "backend of the navigation mesh", lacks);
}

std::vector<std::uint8_t> NavMesh2D::encode() const {
    requireCapability(capabilities.files, NavMesh2DClient::kWithoutFiles);
    return backend->encode();
}

NavMesh2D NavMesh2D::decode(const Backend2D& backend, std::span<const std::uint8_t> bytes, std::string_view file) {
    backend.requireCapability(backend.getCapabilities().files, NavMesh2DClient::kWithoutFiles);
    return NavMesh2D(backend.decode(bytes, file));
}

const NavMeshSettings2D& NavMesh2D::getSettings() const noexcept {
    return backend->getSettings();
}

const math::Rect2D& NavMesh2D::getBounds() const noexcept {
    return backend->getBounds();
}

std::size_t NavMesh2D::getTileCount() const noexcept {
    return backend->getTileCount();
}

std::size_t NavMesh2D::getPolygonCount() const noexcept {
    return backend->getPolygonCount();
}

const std::vector<std::string>& NavMesh2D::getAreas() const noexcept {
    return backend->getAreas();
}

std::uint8_t NavMesh2D::getArea(std::string_view name) const {
    if (name == SourceGeometry2D::kNone) {
        return SourceGeometry2D::kNoneArea;
    }

    const std::vector<std::string>& areas = backend->getAreas();
    for (std::size_t index = 0; index < areas.size(); ++index) {
        if (areas[index] == name) {
            return static_cast<std::uint8_t>(index + 1);
        }
    }

    throw std::invalid_argument("The navigation mesh has no area \"" + std::string(name) + "\". Name it in the geometry that the mesh builds from.");
}

void NavMesh2D::requirePoint(math::Vec2 point) {
    if (!point.isFinite()) {
        throw std::invalid_argument("The points of a query of a navigation mesh must be finite numbers.");
    }
}

std::optional<NavMesh2D::Location> NavMesh2D::findNearest(math::Vec2 point, const QueryOptions& options) const {
    requirePoint(point);
    return backend->findNearest(point, options);
}

NavMesh2D::Path NavMesh2D::findPath(math::Vec2 start, math::Vec2 goal, const QueryOptions& options) const {
    requirePoint(start);
    requirePoint(goal);
    if (!std::isfinite(options.radius) || options.radius < 0.0F) {
        throw std::invalid_argument("The radius of a path search must be a finite number of at least zero.");
    }
    if (options.maxPolygons == 0 || options.maxPoints < 2) {
        throw std::invalid_argument("A path search keeps at least 1 polygon and 2 points.");
    }

    return backend->findPath(start, goal, options);
}

std::optional<NavRayHit2D> NavMesh2D::raycast(math::Vec2 start, math::Vec2 end, const QueryOptions& options) const {
    requireCapability(capabilities.walls, NavMesh2DClient::kWithoutWalls);
    requirePoint(start);
    requirePoint(end);
    return backend->raycast(start, end, options);
}

std::optional<NavMesh2D::Location> NavMesh2D::moveAlongSurface(math::Vec2 start, math::Vec2 end, const QueryOptions& options) const {
    requireCapability(capabilities.walls, NavMesh2DClient::kWithoutWalls);
    requirePoint(start);
    requirePoint(end);
    return backend->moveAlongSurface(start, end, options);
}

std::optional<NavMesh2D::WallHit> NavMesh2D::findDistanceToWall(math::Vec2 point, float radius, const QueryOptions& options) const {
    requireCapability(capabilities.walls, NavMesh2DClient::kWithoutWalls);
    requirePoint(point);
    if (!std::isfinite(radius) || radius <= 0.0F) {
        throw std::invalid_argument("The radius of a search for walls must be a finite number above zero.");
    }

    return backend->findDistanceToWall(point, radius, options);
}

std::optional<NavMesh2D::Location> NavMesh2D::findRandomPoint(math::Random& random, const QueryOptions& options) const {
    requireCapability(capabilities.randomPoints, NavMesh2DClient::kWithoutRandomPoints);
    return backend->findRandomPoint(random, options);
}

std::optional<NavMesh2D::Location> NavMesh2D::findRandomPointAround(math::Vec2 center, float radius, math::Random& random, const QueryOptions& options) const {
    requireCapability(capabilities.randomPoints, NavMesh2DClient::kWithoutRandomPoints);
    requirePoint(center);
    if (!std::isfinite(radius) || radius <= 0.0F) {
        throw std::invalid_argument("The radius of a random point around a center must be a finite number above zero.");
    }

    return backend->findRandomPointAround(center, radius, random, options);
}

void NavMesh2D::requireObstacle(const NavObstacle2D& obstacle) {
    if (!obstacle.position.isFinite() || !std::isfinite(obstacle.rotation)) {
        throw std::invalid_argument("The position and the rotation of an obstacle must be finite numbers.");
    }

    switch (obstacle.shape) {
    case NavObstacle2D::Shape::Circle:
        if (!std::isfinite(obstacle.radius) || obstacle.radius <= 0.0F) {
            throw std::invalid_argument("The radius of a circle obstacle must be a finite number above zero.");
        }
        return;
    case NavObstacle2D::Shape::Box:
        if (!obstacle.halfExtents.isFinite() || obstacle.halfExtents.x <= 0.0F || obstacle.halfExtents.y <= 0.0F) {
            throw std::invalid_argument("The half extents of a box obstacle must be finite numbers above zero.");
        }
        return;
    case NavObstacle2D::Shape::Polygon:
        if (obstacle.points.size() < 3 || obstacle.points.size() > NavObstacle2D::kMaxPoints) {
            throw std::invalid_argument("A polygon obstacle needs from 3 to 256 points.");
        }
        for (const math::Vec2 point : obstacle.points) {
            if (!point.isFinite()) {
                throw std::invalid_argument("The points of a polygon obstacle must be finite numbers.");
            }
        }
        return;
    }
}

std::uint32_t NavMesh2D::addObstacle(const NavObstacle2D& obstacle) {
    requireCapability(capabilities.obstacles, NavMesh2DClient::kWithoutObstacles);
    requireObstacle(obstacle);
    const std::size_t limit = backend->getSettings().maxObstacles;
    if (backend->getObstacleCount() >= limit) {
        throw std::invalid_argument("The navigation mesh holds at most " + std::to_string(limit) + " obstacles, the \"maxObstacles\" of its settings.");
    }

    return backend->addObstacle(obstacle);
}

void NavMesh2D::setObstacle(std::uint32_t id, const NavObstacle2D& obstacle) {
    requireCapability(capabilities.obstacles, NavMesh2DClient::kWithoutObstacles);
    requireObstacle(obstacle);
    if (!backend->getObstacle(id)) {
        throw std::invalid_argument("The navigation mesh has no obstacle " + std::to_string(id) + ".");
    }

    backend->setObstacle(id, obstacle);
}

bool NavMesh2D::removeObstacle(std::uint32_t id) {
    return backend->removeObstacle(id);
}

std::optional<NavObstacle2D> NavMesh2D::getObstacle(std::uint32_t id) const {
    return backend->getObstacle(id);
}

std::size_t NavMesh2D::getObstacleCount() const noexcept {
    return backend->getObstacleCount();
}

std::uint32_t NavMesh2D::addLink(const NavLink2D& link) {
    requireCapability(capabilities.links, NavMesh2DClient::kWithoutLinks);
    SourceGeometry2D::requireLink(link);
    static_cast<void>(getArea(link.area));

    return backend->addLink(link);
}

bool NavMesh2D::removeLink(std::uint32_t id) {
    return backend->removeLink(id);
}

std::optional<NavLink2D> NavMesh2D::getLink(std::uint32_t id) const {
    return backend->getLink(id);
}

std::size_t NavMesh2D::getLinkCount() const noexcept {
    return backend->getLinkCount();
}

void NavMesh2D::rebuild(std::shared_ptr<const SourceGeometry2D> source, const math::Rect2D& area) {
    requireCapability(capabilities.rebuilds, NavMesh2DClient::kWithoutRebuilds);
    if (!(area.width >= 0.0F) || !(area.height >= 0.0F) || !backend->getBounds().intersects(area)) {
        throw std::invalid_argument("The area of a rebuild must touch the bounds that the navigation mesh was built for.");
    }

    backend->rebuild(std::move(source), area);
}

void NavMesh2D::update(core::JobSystem* jobs) {
    backend->update(jobs);
}

void NavMesh2D::whenUpToDate(std::function<void(core::Result<void>)> callback, core::Lifetime owner) {
    if (!owner.isEnded()) {
        backend->whenUpToDate(std::move(callback), std::move(owner));
    }
}

bool NavMesh2D::isUpToDate() const noexcept {
    return backend->isUpToDate();
}

std::size_t NavMesh2D::getPendingTileCount() const noexcept {
    return backend->getPendingTileCount();
}

NavMesh2D::Triangles NavMesh2D::getTriangles() const {
    requireCapability(capabilities.triangles, NavMesh2DClient::kWithoutTriangles);
    return backend->getTriangles();
}

void NavMesh2D::debugDraw(const debug::DebugDrawClient& target) const {
    requireCapability(capabilities.debugDrawing, NavMesh2DClient::kWithoutDebugDrawing);
    backend->debugDraw(target);
}

} // namespace haylen::navigation2d
