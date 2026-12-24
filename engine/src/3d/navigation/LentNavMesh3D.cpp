#include "3d/navigation/LentNavMesh3D.hpp"

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "3d/navigation/ContractTypes3D.hpp"
#include "3d/navigation/LentCrowd3D.hpp"
#include "core/ContractFailure.hpp"
#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::navigation3d {

NavMesh3DClient LentNavMesh3D::lend(std::shared_ptr<NavMesh3D> lent, core::JobSystem* jobSystem) {
    auto* holder = new LentNavMesh3D(std::move(lent), jobSystem);
    return holder->getClient();
}

std::shared_ptr<NavMesh3D> LentNavMesh3D::find(NavMesh3DClient object) noexcept {
    const auto* holder = dynamic_cast<const LentNavMesh3D*>(NavMesh3DProvider::findProvider(object.getObject()));
    return holder != nullptr ? holder->mesh : nullptr;
}

template <typename Query> auto LentNavMesh3D::ask(const NavMesh3DClient::Query& query, Query&& run) const {
    // clang-format off
    return core::ContractError::asInvalidResult([&query, &run] {
        const NavQueryFilter3D filter = ContractTypes3D::fromContract(query.filter);
        const NavMesh3D::QueryOptions options = ContractTypes3D::fromContract(query, filter);
        return run(options);
    });
    // clang-format on
}

void LentNavMesh3D::encode(HaylenSink pieces) {
    const std::vector<std::uint8_t> bytes = mesh->encode();
    ContractTypes3D::write(pieces, NavMesh3DClient::Piece{.data = std::as_bytes(std::span(bytes))});
}

NavMesh3DClient::Facts LentNavMesh3D::getFacts() noexcept {
    return {.settings = ContractTypes3D::toContract(mesh->getSettings()), .bounds = mesh->getBounds(), .tiles = static_cast<std::uint32_t>(mesh->getTileCount())};
}

void LentNavMesh3D::readAreas(HaylenSink areas) noexcept {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [this, areas] {
        for (const std::string& area : mesh->getAreas()) {
            ContractTypes3D::write(areas, NavMesh3DClient::Area{.name = area});
        }
    });
    // clang-format on
}

NavMesh3DClient::Counts LentNavMesh3D::getCounts() noexcept {
    return {
        .polygons = static_cast<std::uint32_t>(mesh->getPolygonCount()),
        .obstacles = static_cast<std::uint32_t>(mesh->getObstacleCount()),
        .links = static_cast<std::uint32_t>(mesh->getLinkCount()),
        .pendingTiles = static_cast<std::uint32_t>(mesh->getPendingTileCount()),
        .upToDate = mesh->isUpToDate(),
    };
}

NavMesh3DClient::Location LentNavMesh3D::findNearest(math::Vec3 point, const NavMesh3DClient::Query& query) {
    return ContractTypes3D::toContract(ask(query, [this, point](const NavMesh3D::QueryOptions& options) { return mesh->findNearest(point, options); }));
}

NavMesh3DClient::PathFacts LentNavMesh3D::findPath(math::Vec3 start, math::Vec3 goal, const NavMesh3DClient::Query& query, HaylenSink points) {
    const NavMesh3D::Path path = ask(query, [this, start, goal](const NavMesh3D::QueryOptions& options) { return mesh->findPath(start, goal, options); });
    for (std::size_t index = 0; index < path.points.size(); ++index) {
        ContractTypes3D::write(points, NavMesh3DClient::PathPoint{.position = path.points[index], .link = path.links[index]});
    }

    return {.status = ContractTypes3D::toEnum<NavMesh3DClient::PathStatus>(path.status), .length = path.length};
}

NavMesh3DClient::Hit LentNavMesh3D::raycast(math::Vec3 start, math::Vec3 end, const NavMesh3DClient::Query& query) {
    const std::optional<NavRayHit3D> hit = ask(query, [this, start, end](const NavMesh3D::QueryOptions& options) { return mesh->raycast(start, end, options); });
    if (!hit) {
        return {};
    }

    return {.hit = true, .point = hit->hit.point, .normal = hit->hit.normal, .distance = hit->hit.distance, .fraction = hit->hit.fraction, .polygon = hit->polygon};
}

NavMesh3DClient::Location LentNavMesh3D::moveAlongSurface(math::Vec3 start, math::Vec3 end, const NavMesh3DClient::Query& query) {
    return ContractTypes3D::toContract(ask(query, [this, start, end](const NavMesh3D::QueryOptions& options) { return mesh->moveAlongSurface(start, end, options); }));
}

NavMesh3DClient::WallHit LentNavMesh3D::findDistanceToWall(math::Vec3 point, float radius, const NavMesh3DClient::Query& query) {
    const std::optional<NavMesh3D::WallHit> wall = ask(query, [this, point, radius](const NavMesh3D::QueryOptions& options) { return mesh->findDistanceToWall(point, radius, options); });
    if (!wall) {
        return {};
    }

    return {.found = true, .distance = wall->distance, .position = wall->position, .normal = wall->normal};
}

NavMesh3DClient::Location LentNavMesh3D::findRandomPoint(std::uint64_t seed, const NavMesh3DClient::Query& query) {
    math::Random random(seed);
    return ContractTypes3D::toContract(ask(query, [this, &random](const NavMesh3D::QueryOptions& options) { return mesh->findRandomPoint(random, options); }));
}

NavMesh3DClient::Location LentNavMesh3D::findRandomPointAround(math::Vec3 center, float radius, std::uint64_t seed, const NavMesh3DClient::Query& query) {
    math::Random random(seed);
    return ContractTypes3D::toContract(ask(query, [this, center, radius, &random](const NavMesh3D::QueryOptions& options) { return mesh->findRandomPointAround(center, radius, random, options); }));
}

std::uint32_t LentNavMesh3D::addObstacle(const NavMesh3DClient::Obstacle& obstacle) {
    return core::ContractError::asInvalidResult([this, &obstacle] { return mesh->addObstacle(ContractTypes3D::fromContract(obstacle)); });
}

void LentNavMesh3D::setObstacle(std::uint32_t id, const NavMesh3DClient::Obstacle& obstacle) {
    core::ContractError::asInvalidResult([this, id, &obstacle] { mesh->setObstacle(id, ContractTypes3D::fromContract(obstacle)); });
}

bool LentNavMesh3D::removeObstacle(std::uint32_t id) {
    return core::ContractError::asInvalidResult([this, id] { return mesh->removeObstacle(id); });
}

NavMesh3DClient::FoundObstacle LentNavMesh3D::getObstacle(std::uint32_t id) {
    const std::optional<NavObstacle3D> obstacle = core::ContractError::asInvalidResult([this, id] { return mesh->getObstacle(id); });
    if (!obstacle) {
        return {};
    }

    return {.found = true, .obstacle = ContractTypes3D::toContract(*obstacle)};
}

std::uint32_t LentNavMesh3D::addLink(const Link3D& link) {
    return core::ContractError::asInvalidResult([this, &link] { return mesh->addLink(ContractTypes3D::fromContract(link)); });
}

bool LentNavMesh3D::removeLink(std::uint32_t id) {
    return core::ContractError::asInvalidResult([this, id] { return mesh->removeLink(id); });
}

// The area of the answer stays valid until the next `getLink`.
NavMesh3DClient::FoundLink LentNavMesh3D::getLink(std::uint32_t id) {
    std::optional<NavLink3D> link = core::ContractError::asInvalidResult([this, id] { return mesh->getLink(id); });
    if (!link) {
        return {};
    }

    answeredLink = std::move(*link);
    return {.found = true, .link = ContractTypes3D::toContract(answeredLink)};
}

void LentNavMesh3D::rebuild(const NavGeometry3D& geometry, math::Box3D area) {
    // clang-format off
    core::ContractError::asInvalidResult([this, &geometry, area] {
        std::shared_ptr<const SourceGeometry3D> source = ContractTypes3D::fromContract(geometry);
        mesh->rebuild(std::move(source), area);
    });
    // clang-format on
}

void LentNavMesh3D::update() {
    mesh->update(jobs);
}

void LentNavMesh3D::whenUpToDate(HaylenCallback done) noexcept {
    platform::BoundaryGuard::run(__func__, [this, done] { mesh->whenUpToDate(settleWith(done), lifetime.getLifetime()); });
}

// The callback of the plugin is released once the mesh called it or the holder released the mesh, whichever comes first.
std::function<void(core::Result<void>)> LentNavMesh3D::settleWith(HaylenCallback done) {
    auto held = std::make_shared<core::ContractCallback>(done);
    // clang-format off
    return [held](const core::Result<void>& result) {
        const auto failure = core::ContractFailure::of(result);
        const HaylenNavigation3DNavMesh3DSettled arguments = NavMesh3DClient::Settled::toC({.code = failure.code, .message = failure.message});
        held->invoke(arguments.header);
    };
    // clang-format on
}

void LentNavMesh3D::readTriangles(HaylenSink triangles) noexcept {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [this, triangles] {
        const NavMesh3D::Triangles surface = mesh->getTriangles();
        for (std::size_t triangle = 0; triangle < surface.areas.size(); ++triangle) {
            const std::size_t corner = triangle * 3;
            ContractTypes3D::write(triangles, NavMesh3DClient::Triangle{.a = surface.corners[corner], .b = surface.corners[corner + 1], .c = surface.corners[corner + 2], .area = surface.areas[triangle]});
        }
    });
    // clang-format on
}

void LentNavMesh3D::drawDebug(debug::DebugDrawClient target) noexcept {
    platform::BoundaryGuard::run(__func__, [this, target] { mesh->debugDraw(target); });
}

Crowd3DClient LentNavMesh3D::createCrowd(const Crowd3DClient::Options& options) {
    std::shared_ptr<Crowd3D> crowd = core::ContractError::asInvalidResult([this, &options] { return std::make_shared<Crowd3D>(*mesh, ContractTypes3D::fromContract(options)); });
    return LentCrowd3D::lend(std::move(crowd), jobs);
}

void LentNavMesh3D::release() noexcept {
    delete this;
}

} // namespace haylen::navigation3d
