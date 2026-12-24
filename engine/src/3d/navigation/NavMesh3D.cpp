#include "haylen/3d/navigation/NavMesh3D.hpp"

#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/3d/navigation/Backend3D.hpp"
#include "haylen/3d/navigation/NavMesh3DClient.hpp"
#include "haylen/3d/navigation/NavMeshBackend3D.hpp"
#include "haylen/core/ContractCapabilities.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/TypeBuilder.hpp"

namespace haylen::navigation3d {

const NavMesh3D::QueryOptions NavMesh3D::kDefaultQuery{};

void NavMesh3D::QueryOptions::validate() const {
    if (!searchExtents.isFinite() || searchExtents.x < 0.0F || searchExtents.y < 0.0F || searchExtents.z < 0.0F) {
        throw std::invalid_argument("The option \"searchExtents\" of a query of a navigation mesh must be a vector of finite numbers of at least zero.");
    }
}

void NavMesh3D::describe(core::TypeBuilder<NavMesh3D>& type) {
    // clang-format off
    type.name("NavMesh3D")
        .property<&NavMesh3D::getTileCount>("tileCount", {.flags = {.inspect = true}})
        .property<&NavMesh3D::getPolygonCount>("polygonCount", {.flags = {.inspect = true}})
        .property<&NavMesh3D::getObstacleCount>("obstacleCount", {.flags = {.inspect = true}})
        .property<&NavMesh3D::getLinkCount>("linkCount", {.flags = {.inspect = true}})
        .property<&NavMesh3D::getPendingTileCount>("pendingTiles", {.flags = {.inspect = true}})
        .property<&NavMesh3D::isUpToDate>("upToDate", {.flags = {.inspect = true}});
    // clang-format on
}

NavMesh3D::NavMesh3D(std::unique_ptr<NavMeshBackend3D> value) : backend(std::move(value)) {
    if (backend == nullptr) {
        throw std::invalid_argument("A navigation mesh needs the part that its backend made for it.");
    }

    capabilities = backend->getCapabilities();
}

NavMesh3D::NavMesh3D(NavMesh3D&& other) noexcept = default;
NavMesh3D& NavMesh3D::operator=(NavMesh3D&& other) noexcept = default;
NavMesh3D::~NavMesh3D() = default;

NavMesh3D NavMesh3D::build(const Backend3D& backend, const SourceGeometry3D& source, const NavMeshSettings3D& settings) {
    requireBake(backend, source, settings);
    return NavMesh3D(backend.bake(source, settings));
}

void NavMesh3D::buildAsync(core::JobSystem& jobs, const Backend3D& backend, std::shared_ptr<const SourceGeometry3D> source, const NavMeshSettings3D& settings, BuildCallback callback, core::Lifetime owner) {
    requireBake(backend, *source, settings);

    // clang-format off
    backend.bakeAsync(jobs, std::move(source), settings, [callback = std::move(callback)](core::Result<std::unique_ptr<NavMeshBackend3D>> baked) {
        callback(baked.isOk() ? core::Result<NavMesh3D>(NavMesh3D(std::move(baked).getValue())) : core::Result<NavMesh3D>(std::move(baked).getFailure()));
    }, std::move(owner));
    // clang-format on
}

void NavMesh3D::requireBake(const Backend3D& backend, const SourceGeometry3D& source, const NavMeshSettings3D& settings) {
    settings.validate();
    if (source.isEmpty()) {
        throw std::invalid_argument("The geometry of a navigation mesh holds no triangles, so there is nothing to bake.");
    }

    const NavigationCapabilities3D offered = backend.getCapabilities();
    backend.requireCapability(offered.links || source.getLinks().empty(), NavMesh3DClient::kWithoutLinks);
    backend.requireCapability(offered.obstacles || !settings.obstacles, NavMesh3DClient::kWithoutObstacles);
}

void NavMesh3D::requireCapability(bool named, std::string_view lacks) const {
    core::ContractCapabilities::require(named, "backend of the navigation mesh", lacks);
}

std::vector<std::uint8_t> NavMesh3D::encode() const {
    requireCapability(capabilities.files, NavMesh3DClient::kWithoutFiles);
    return backend->encode();
}

NavMesh3D NavMesh3D::decode(const Backend3D& backend, std::span<const std::uint8_t> bytes, std::string_view file) {
    backend.requireCapability(backend.getCapabilities().files, NavMesh3DClient::kWithoutFiles);
    return NavMesh3D(backend.decode(bytes, file));
}

const NavMeshSettings3D& NavMesh3D::getSettings() const noexcept {
    return backend->getSettings();
}

const math::Box3D& NavMesh3D::getBounds() const noexcept {
    return backend->getBounds();
}

std::size_t NavMesh3D::getTileCount() const noexcept {
    return backend->getTileCount();
}

std::size_t NavMesh3D::getPolygonCount() const noexcept {
    return backend->getPolygonCount();
}

const std::vector<std::string>& NavMesh3D::getAreas() const noexcept {
    return backend->getAreas();
}

std::uint8_t NavMesh3D::getArea(std::string_view name) const {
    if (name == SourceGeometry3D::kNone) {
        return SourceGeometry3D::kNoneArea;
    }

    const std::vector<std::string>& areas = backend->getAreas();
    for (std::size_t index = 0; index < areas.size(); ++index) {
        if (areas[index] == name) {
            return static_cast<std::uint8_t>(index + 1);
        }
    }

    throw std::invalid_argument("The navigation mesh has no area \"" + std::string(name) + "\". Name it in the geometry that the mesh bakes from.");
}

std::optional<NavMesh3D::Location> NavMesh3D::findNearest(math::Vec3 point, const QueryOptions& options) const {
    options.validate();
    return backend->findNearest(point, options);
}

NavMesh3D::Path NavMesh3D::findPath(math::Vec3 start, math::Vec3 goal, const QueryOptions& options) const {
    options.validate();
    if (options.maxPolygons == 0 || options.maxPoints < 2) {
        throw std::invalid_argument("A path search keeps at least 1 polygon and 2 points.");
    }

    return backend->findPath(start, goal, options);
}

std::optional<NavRayHit3D> NavMesh3D::raycast(math::Vec3 start, math::Vec3 end, const QueryOptions& options) const {
    requireCapability(capabilities.walls, NavMesh3DClient::kWithoutWalls);
    options.validate();
    return backend->raycast(start, end, options);
}

std::optional<NavMesh3D::Location> NavMesh3D::moveAlongSurface(math::Vec3 start, math::Vec3 end, const QueryOptions& options) const {
    requireCapability(capabilities.walls, NavMesh3DClient::kWithoutWalls);
    options.validate();
    return backend->moveAlongSurface(start, end, options);
}

std::optional<NavMesh3D::WallHit> NavMesh3D::findDistanceToWall(math::Vec3 point, float radius, const QueryOptions& options) const {
    requireCapability(capabilities.walls, NavMesh3DClient::kWithoutWalls);
    options.validate();
    if (!std::isfinite(radius) || radius <= 0.0F) {
        throw std::invalid_argument("The radius of a search for walls must be a finite number of meters above zero.");
    }

    return backend->findDistanceToWall(point, radius, options);
}

std::optional<NavMesh3D::Location> NavMesh3D::findRandomPoint(math::Random& random, const QueryOptions& options) const {
    requireCapability(capabilities.randomPoints, NavMesh3DClient::kWithoutRandomPoints);
    options.validate();
    return backend->findRandomPoint(random, options);
}

std::optional<NavMesh3D::Location> NavMesh3D::findRandomPointAround(math::Vec3 center, float radius, math::Random& random, const QueryOptions& options) const {
    requireCapability(capabilities.randomPoints, NavMesh3DClient::kWithoutRandomPoints);
    options.validate();
    if (!std::isfinite(radius) || radius <= 0.0F) {
        throw std::invalid_argument("The radius of a random point around a center must be a finite number of meters above zero.");
    }

    return backend->findRandomPointAround(center, radius, random, options);
}

void NavMesh3D::requireObstacle(const NavObstacle3D& obstacle) const {
    if (!backend->getSettings().obstacles) {
        throw std::invalid_argument("This navigation mesh was baked without obstacles. Bake it with the setting \"obstacles\" to add them.");
    }
    if (!obstacle.position.isFinite() || !std::isfinite(obstacle.yaw)) {
        throw std::invalid_argument("The position and the yaw of an obstacle must be finite numbers.");
    }

    const bool cylinder = obstacle.shape == NavObstacle3D::Shape::Cylinder;
    const bool sized = cylinder ? std::isfinite(obstacle.radius) && obstacle.radius > 0.0F && std::isfinite(obstacle.height) && obstacle.height > 0.0F : obstacle.halfExtents.isFinite() && obstacle.halfExtents.x > 0.0F && obstacle.halfExtents.y > 0.0F && obstacle.halfExtents.z > 0.0F;
    if (!sized) {
        throw std::invalid_argument(cylinder ? "The radius and the height of a cylinder obstacle must be finite numbers above zero." : "The half extents of a box obstacle must be finite numbers above zero.");
    }
}

std::uint32_t NavMesh3D::addObstacle(const NavObstacle3D& obstacle) {
    requireCapability(capabilities.obstacles, NavMesh3DClient::kWithoutObstacles);
    requireObstacle(obstacle);
    const std::size_t limit = backend->getSettings().maxObstacles;
    if (backend->getObstacleCount() >= limit) {
        throw std::invalid_argument("The navigation mesh holds at most " + std::to_string(limit) + " obstacles, the \"maxObstacles\" it was baked with.");
    }

    return backend->addObstacle(obstacle);
}

void NavMesh3D::setObstacle(std::uint32_t id, const NavObstacle3D& obstacle) {
    requireCapability(capabilities.obstacles, NavMesh3DClient::kWithoutObstacles);
    requireObstacle(obstacle);
    if (!backend->getObstacle(id)) {
        throw std::invalid_argument("The navigation mesh has no obstacle " + std::to_string(id) + ".");
    }

    backend->setObstacle(id, obstacle);
}

bool NavMesh3D::removeObstacle(std::uint32_t id) {
    return backend->removeObstacle(id);
}

std::optional<NavObstacle3D> NavMesh3D::getObstacle(std::uint32_t id) const {
    return backend->getObstacle(id);
}

std::size_t NavMesh3D::getObstacleCount() const noexcept {
    return backend->getObstacleCount();
}

std::uint32_t NavMesh3D::addLink(const NavLink3D& link) {
    requireCapability(capabilities.links, NavMesh3DClient::kWithoutLinks);
    SourceGeometry3D::requireLink(link);
    static_cast<void>(getArea(link.area));

    return backend->addLink(link);
}

bool NavMesh3D::removeLink(std::uint32_t id) {
    return backend->removeLink(id);
}

std::optional<NavLink3D> NavMesh3D::getLink(std::uint32_t id) const {
    return backend->getLink(id);
}

std::size_t NavMesh3D::getLinkCount() const noexcept {
    return backend->getLinkCount();
}

void NavMesh3D::rebuild(std::shared_ptr<const SourceGeometry3D> source, const math::Box3D& area) {
    requireCapability(capabilities.rebuilds, NavMesh3DClient::kWithoutRebuilds);
    const math::Box3D& bounds = backend->getBounds();
    const bool touches = area.max.x >= bounds.min.x && area.min.x <= bounds.max.x && area.max.z >= bounds.min.z && area.min.z <= bounds.max.z;
    if (area.isEmpty() || !touches) {
        throw std::invalid_argument("The area of a rebuild must touch the bounds that the navigation mesh was baked for.");
    }

    backend->rebuild(std::move(source), area);
}

void NavMesh3D::update(core::JobSystem* jobs) {
    backend->update(jobs);
}

void NavMesh3D::whenUpToDate(std::function<void(core::Result<void>)> callback, core::Lifetime owner) {
    if (!owner.isEnded()) {
        backend->whenUpToDate(std::move(callback), std::move(owner));
    }
}

bool NavMesh3D::isUpToDate() const noexcept {
    return backend->isUpToDate();
}

std::size_t NavMesh3D::getPendingTileCount() const noexcept {
    return backend->getPendingTileCount();
}

NavMesh3D::Triangles NavMesh3D::getTriangles() const {
    requireCapability(capabilities.triangles, NavMesh3DClient::kWithoutTriangles);
    return backend->getTriangles();
}

void NavMesh3D::debugDraw(const debug::DebugDrawClient& target) const {
    requireCapability(capabilities.debugDrawing, NavMesh3DClient::kWithoutDebugDrawing);
    backend->debugDraw(target);
}

} // namespace haylen::navigation3d
