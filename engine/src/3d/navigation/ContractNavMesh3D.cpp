#include "3d/navigation/ContractNavMesh3D.hpp"

#include <string>
#include <utility>

#include "3d/navigation/ContractCrowd3D.hpp"
#include "3d/navigation/ContractTypes3D.hpp"
#include "haylen/core/ContractCapabilities.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Result.hpp"

namespace haylen::navigation3d {

ContractNavMesh3D::ContractNavMesh3D(NavMesh3DClient mesh, const NavigationCapabilities3D& offered, std::string_view name) : client(mesh), capabilities(offered), described(name) {
    const NavMesh3DClient::Facts facts = client.getFacts();
    settings = ContractTypes3D::fromContract(facts.settings);
    bounds = facts.bounds;
    tileCount = facts.tiles;
    client.readAreas(ContractTypes3D::appendAreasTo(areas));
}

ContractNavMesh3D::~ContractNavMesh3D() {
    client.release();
}

NavigationCapabilities3D ContractNavMesh3D::getCapabilities() const noexcept {
    return capabilities;
}

bool ContractNavMesh3D::isChanging() const noexcept {
    return capabilities.obstacles || capabilities.links || capabilities.rebuilds;
}

std::vector<std::uint8_t> ContractNavMesh3D::encode() const {
    std::vector<std::uint8_t> bytes;
    client.encode(ContractTypes3D::appendBytesTo(bytes));
    return bytes;
}

const NavMeshSettings3D& ContractNavMesh3D::getSettings() const noexcept {
    return settings;
}

const math::Box3D& ContractNavMesh3D::getBounds() const noexcept {
    return bounds;
}

std::size_t ContractNavMesh3D::getTileCount() const noexcept {
    return tileCount;
}

std::size_t ContractNavMesh3D::getPolygonCount() const noexcept {
    return client.getCounts().polygons;
}

const std::vector<std::string>& ContractNavMesh3D::getAreas() const noexcept {
    return areas;
}

std::optional<NavMesh3D::Location> ContractNavMesh3D::findNearest(math::Vec3 point, const NavMesh3D::QueryOptions& options) const {
    return ContractTypes3D::fromContract(client.findNearest(point, ContractTypes3D::toContract(options)));
}

NavMesh3D::Path ContractNavMesh3D::findPath(math::Vec3 start, math::Vec3 goal, const NavMesh3D::QueryOptions& options) const {
    NavMesh3D::Path path;
    const NavMesh3DClient::PathFacts facts = client.findPath(start, goal, ContractTypes3D::toContract(options), ContractTypes3D::appendPointsTo(path));
    path.status = ContractTypes3D::toEnum<NavMesh3D::Path::Status>(facts.status);
    path.length = facts.length;
    return path;
}

std::optional<NavRayHit3D> ContractNavMesh3D::raycast(math::Vec3 start, math::Vec3 end, const NavMesh3D::QueryOptions& options) const {
    const NavMesh3DClient::Hit hit = client.raycast(start, end, ContractTypes3D::toContract(options));
    if (!hit.hit) {
        return std::nullopt;
    }

    return NavRayHit3D{.hit = {.point = hit.point, .normal = hit.normal, .distance = hit.distance, .fraction = hit.fraction}, .polygon = hit.polygon};
}

std::optional<NavMesh3D::Location> ContractNavMesh3D::moveAlongSurface(math::Vec3 start, math::Vec3 end, const NavMesh3D::QueryOptions& options) const {
    return ContractTypes3D::fromContract(client.moveAlongSurface(start, end, ContractTypes3D::toContract(options)));
}

std::optional<NavMesh3D::WallHit> ContractNavMesh3D::findDistanceToWall(math::Vec3 point, float radius, const NavMesh3D::QueryOptions& options) const {
    const NavMesh3DClient::WallHit wall = client.findDistanceToWall(point, radius, ContractTypes3D::toContract(options));
    if (!wall.found) {
        return std::nullopt;
    }

    return NavMesh3D::WallHit{.distance = wall.distance, .position = wall.position, .normal = wall.normal};
}

// A draw of a plugin takes a seed from the random generator of the caller, so the same generator draws the same points.
std::optional<NavMesh3D::Location> ContractNavMesh3D::findRandomPoint(math::Random& random, const NavMesh3D::QueryOptions& options) const {
    const std::uint64_t seed = random.nextU64();
    return ContractTypes3D::fromContract(client.findRandomPoint(seed, ContractTypes3D::toContract(options)));
}

std::optional<NavMesh3D::Location> ContractNavMesh3D::findRandomPointAround(math::Vec3 center, float radius, math::Random& random, const NavMesh3D::QueryOptions& options) const {
    const std::uint64_t seed = random.nextU64();
    return ContractTypes3D::fromContract(client.findRandomPointAround(center, radius, seed, ContractTypes3D::toContract(options)));
}

std::uint32_t ContractNavMesh3D::addObstacle(const NavObstacle3D& obstacle) {
    return client.addObstacle(ContractTypes3D::toContract(obstacle));
}

void ContractNavMesh3D::setObstacle(std::uint32_t id, const NavObstacle3D& obstacle) {
    client.setObstacle(id, ContractTypes3D::toContract(obstacle));
}

bool ContractNavMesh3D::removeObstacle(std::uint32_t id) {
    return client.removeObstacle(id);
}

std::optional<NavObstacle3D> ContractNavMesh3D::getObstacle(std::uint32_t id) const {
    const NavMesh3DClient::FoundObstacle found = client.getObstacle(id);
    if (!found.found) {
        return std::nullopt;
    }

    return ContractTypes3D::fromContract(found.obstacle);
}

std::size_t ContractNavMesh3D::getObstacleCount() const noexcept {
    return client.getCounts().obstacles;
}

std::uint32_t ContractNavMesh3D::addLink(const NavLink3D& link) {
    return client.addLink(ContractTypes3D::toContract(link));
}

bool ContractNavMesh3D::removeLink(std::uint32_t id) {
    return client.removeLink(id);
}

std::optional<NavLink3D> ContractNavMesh3D::getLink(std::uint32_t id) const {
    const NavMesh3DClient::FoundLink found = client.getLink(id);
    if (!found.found) {
        return std::nullopt;
    }

    return ContractTypes3D::fromContract(found.link);
}

std::size_t ContractNavMesh3D::getLinkCount() const noexcept {
    return client.getCounts().links;
}

void ContractNavMesh3D::rebuild(std::shared_ptr<const SourceGeometry3D> source, const math::Box3D& area) {
    ContractTypes3D::GeometryLists lists;
    const NavGeometry3D geometry = ContractTypes3D::toContract(*source, lists);
    client.rebuild(geometry, area);
}

// The mesh of a plugin spreads its rebuilds over the jobs of `haylen.core.Jobs` itself. Those whose wait the plugin let go hear so here.
void ContractNavMesh3D::update(core::JobSystem*) {
    client.update();
    waits.deliver();
}

void ContractNavMesh3D::whenUpToDate(std::function<void(core::Result<void>)> callback, core::Lifetime owner) {
    if (!isChanging()) {
        callback(core::Result<void>());
        return;
    }

    client.whenUpToDate(waits.wait<NavMesh3DClient::Settled>(std::move(callback), std::move(owner)));
}

std::size_t ContractNavMesh3D::getPendingTileCount() const noexcept {
    return client.getCounts().pendingTiles;
}

// A mesh that still owes an answer is not up to date, so whoever keeps it until then updates it once more.
bool ContractNavMesh3D::isUpToDate() const noexcept {
    return !isChanging() || (!waits.isPending() && client.getCounts().upToDate);
}

NavMesh3D::Triangles ContractNavMesh3D::getTriangles() const {
    NavMesh3D::Triangles triangles;
    client.readTriangles(ContractTypes3D::appendTrianglesTo(triangles));
    return triangles;
}

void ContractNavMesh3D::debugDraw(const debug::DebugDrawClient& target) const {
    client.drawDebug(target);
}

std::unique_ptr<CrowdBackend3D> ContractNavMesh3D::createCrowd(const Crowd3D::Options& options) const {
    const Crowd3DClient::Options crossing = ContractTypes3D::toContract(options);
    const Crowd3DClient crowd = core::ContractError::asInvalidArgument([this, &crossing] { return client.createCrowd(crossing); });
    if (const auto mismatch = crowd.findMismatch(capabilities)) {
        crowd.release();
        throw core::ContractError(HAYLEN_RESULT_FAILED, core::ContractCapabilities::describe(described, "crowd", *mismatch));
    }

    return std::make_unique<ContractCrowd3D>(crowd);
}

} // namespace haylen::navigation3d
