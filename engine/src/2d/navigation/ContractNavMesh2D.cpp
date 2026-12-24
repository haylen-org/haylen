#include "2d/navigation/ContractNavMesh2D.hpp"

#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "2d/navigation/ContractCrowd2D.hpp"
#include "2d/navigation/ContractTypes2D.hpp"
#include "core/ContractFailure.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Result.hpp"

namespace haylen::navigation2d {

ContractNavMesh2D::ContractNavMesh2D(NavMesh2DClient mesh) : client(mesh) {
    const NavMesh2DClient::Facts facts = client.getFacts();
    settings = ContractTypes2D::fromContract(facts.settings);
    bounds = facts.bounds;
    tileCount = facts.tiles;
    client.readAreas(ContractTypes2D::appendAreasTo(areas));
}

ContractNavMesh2D::~ContractNavMesh2D() {
    client.release();
}

std::vector<std::uint8_t> ContractNavMesh2D::encode() const {
    std::vector<std::uint8_t> bytes;
    client.encode(ContractTypes2D::appendBytesTo(bytes));
    return bytes;
}

const NavMeshSettings2D& ContractNavMesh2D::getSettings() const noexcept {
    return settings;
}

const math::Rect2D& ContractNavMesh2D::getBounds() const noexcept {
    return bounds;
}

std::size_t ContractNavMesh2D::getTileCount() const noexcept {
    return tileCount;
}

std::size_t ContractNavMesh2D::getPolygonCount() const noexcept {
    return client.getCounts().polygons;
}

const std::vector<std::string>& ContractNavMesh2D::getAreas() const noexcept {
    return areas;
}

std::optional<NavMesh2D::Location> ContractNavMesh2D::findNearest(math::Vec2 point, const NavMesh2D::QueryOptions& options) const {
    return ContractTypes2D::fromContract(client.findNearest(point, ContractTypes2D::toContract(options)));
}

NavMesh2D::Path ContractNavMesh2D::findPath(math::Vec2 start, math::Vec2 goal, const NavMesh2D::QueryOptions& options) const {
    NavMesh2D::Path path;
    const NavMesh2DClient::PathFacts facts = client.findPath(start, goal, ContractTypes2D::toContract(options), ContractTypes2D::appendPointsTo(path));
    path.status = ContractTypes2D::toEnum<NavMesh2D::Path::Status>(facts.status);
    path.length = facts.length;
    return path;
}

std::optional<NavRayHit2D> ContractNavMesh2D::raycast(math::Vec2 start, math::Vec2 end, const NavMesh2D::QueryOptions& options) const {
    const NavMesh2DClient::Hit hit = client.raycast(start, end, ContractTypes2D::toContract(options));
    if (!hit.hit) {
        return std::nullopt;
    }

    return NavRayHit2D{.hit = {.point = hit.point, .normal = hit.normal, .distance = hit.distance, .fraction = hit.fraction}, .polygon = hit.polygon};
}

std::optional<NavMesh2D::Location> ContractNavMesh2D::moveAlongSurface(math::Vec2 start, math::Vec2 end, const NavMesh2D::QueryOptions& options) const {
    return ContractTypes2D::fromContract(client.moveAlongSurface(start, end, ContractTypes2D::toContract(options)));
}

std::optional<NavMesh2D::WallHit> ContractNavMesh2D::findDistanceToWall(math::Vec2 point, float radius, const NavMesh2D::QueryOptions& options) const {
    const NavMesh2DClient::WallHit wall = client.findDistanceToWall(point, radius, ContractTypes2D::toContract(options));
    if (!wall.found) {
        return std::nullopt;
    }

    return NavMesh2D::WallHit{.distance = wall.distance, .position = wall.position, .normal = wall.normal};
}

// A draw of a plugin takes a seed from the random generator of the caller, so the same generator draws the same points.
std::optional<NavMesh2D::Location> ContractNavMesh2D::findRandomPoint(math::Random& random, const NavMesh2D::QueryOptions& options) const {
    const std::uint64_t seed = random.nextU64();
    return ContractTypes2D::fromContract(client.findRandomPoint(seed, ContractTypes2D::toContract(options)));
}

std::optional<NavMesh2D::Location> ContractNavMesh2D::findRandomPointAround(math::Vec2 center, float radius, math::Random& random, const NavMesh2D::QueryOptions& options) const {
    const std::uint64_t seed = random.nextU64();
    return ContractTypes2D::fromContract(client.findRandomPointAround(center, radius, seed, ContractTypes2D::toContract(options)));
}

std::uint32_t ContractNavMesh2D::addObstacle(const NavObstacle2D& obstacle) {
    std::vector<float> points;
    return client.addObstacle(ContractTypes2D::toContract(obstacle, points));
}

void ContractNavMesh2D::setObstacle(std::uint32_t id, const NavObstacle2D& obstacle) {
    std::vector<float> points;
    client.setObstacle(id, ContractTypes2D::toContract(obstacle, points));
}

bool ContractNavMesh2D::removeObstacle(std::uint32_t id) {
    return client.removeObstacle(id);
}

std::optional<NavObstacle2D> ContractNavMesh2D::getObstacle(std::uint32_t id) const {
    const NavMesh2DClient::FoundObstacle found = client.getObstacle(id);
    if (!found.found) {
        return std::nullopt;
    }

    return ContractTypes2D::fromContract(found.obstacle);
}

std::size_t ContractNavMesh2D::getObstacleCount() const noexcept {
    return client.getCounts().obstacles;
}

std::uint32_t ContractNavMesh2D::addLink(const NavLink2D& link) {
    return client.addLink(ContractTypes2D::toContract(link));
}

bool ContractNavMesh2D::removeLink(std::uint32_t id) {
    return client.removeLink(id);
}

std::optional<NavLink2D> ContractNavMesh2D::getLink(std::uint32_t id) const {
    const NavMesh2DClient::FoundLink found = client.getLink(id);
    if (!found.found) {
        return std::nullopt;
    }

    return ContractTypes2D::fromContract(found.link);
}

std::size_t ContractNavMesh2D::getLinkCount() const noexcept {
    return client.getCounts().links;
}

void ContractNavMesh2D::rebuild(std::shared_ptr<const SourceGeometry2D> source, const math::Rect2D& area) {
    ContractTypes2D::GeometryLists lists;
    const NavGeometry2D geometry = ContractTypes2D::toContract(*source, lists);
    client.rebuild(geometry, area);
}

// The mesh of a plugin spreads its rebuilds over the jobs of `haylen.core.Jobs` itself.
void ContractNavMesh2D::update(core::JobSystem*) {
    client.update();
}

// A failure that the ended owner no longer hears becomes an error of the engine, as one that nothing waits for does.
void ContractNavMesh2D::whenUpToDate(std::function<void(core::Result<void>)> callback, core::Lifetime owner) {
    // clang-format off
    std::function<void(const NavMesh2DClient::Settled&)> settle = [callback = std::move(callback), owner = std::move(owner)](const NavMesh2DClient::Settled& settled) {
        const bool failed = core::ContractFailure::isGiven(settled.code, settled.message);
        if (!owner.isEnded()) {
            callback(failed ? core::Result<void>(core::ContractFailure::read(settled.code, std::string(settled.message))) : core::Result<void>());
        } else if (failed) {
            throw std::runtime_error(core::ContractFailure::read(settled.code, std::string(settled.message)).message);
        }
    };
    // clang-format on
    client.whenUpToDate(core::ContractCallback::make(std::move(settle)));
}

std::size_t ContractNavMesh2D::getPendingTileCount() const noexcept {
    return client.getCounts().pendingTiles;
}

bool ContractNavMesh2D::isUpToDate() const noexcept {
    return client.getCounts().upToDate;
}

NavMesh2D::Triangles ContractNavMesh2D::getTriangles() const {
    NavMesh2D::Triangles triangles;
    client.readTriangles(ContractTypes2D::appendTrianglesTo(triangles));
    return triangles;
}

void ContractNavMesh2D::debugDraw(const debug::DebugDrawClient& target) const {
    client.drawDebug(target);
}

std::unique_ptr<CrowdBackend2D> ContractNavMesh2D::createCrowd(const Crowd2D::Options& options) const {
    const Crowd2DClient::Options crossing = ContractTypes2D::toContract(options);
    const Crowd2DClient crowd = core::ContractError::asInvalidArgument([this, &crossing] { return client.createCrowd(crossing); });
    return std::make_unique<ContractCrowd2D>(crowd);
}

} // namespace haylen::navigation2d
