#include "2d/navigation/LentNavMesh2D.hpp"

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "2d/navigation/ContractTypes2D.hpp"
#include "2d/navigation/LentCrowd2D.hpp"
#include "core/ContractFailure.hpp"
#include "haylen/2d/navigation/Crowd2D.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::navigation2d {

NavMesh2DClient LentNavMesh2D::lend(std::shared_ptr<NavMesh2D> lent, core::JobSystem* jobSystem) {
    auto* holder = new LentNavMesh2D(std::move(lent), jobSystem);
    return holder->getClient();
}

std::shared_ptr<NavMesh2D> LentNavMesh2D::find(NavMesh2DClient object) noexcept {
    const auto* holder = dynamic_cast<const LentNavMesh2D*>(NavMesh2DProvider::findProvider(object.getObject()));
    return holder != nullptr ? holder->mesh : nullptr;
}

template <typename Query> auto LentNavMesh2D::ask(const NavMesh2DClient::Query& query, Query&& run) const {
    // clang-format off
    return core::ContractError::asInvalidResult([&query, &run] {
        const NavQueryFilter2D filter = ContractTypes2D::fromContract(query.filter);
        const NavMesh2D::QueryOptions options = ContractTypes2D::fromContract(query, filter);
        return run(options);
    });
    // clang-format on
}

void LentNavMesh2D::encode(HaylenSink pieces) {
    const std::vector<std::uint8_t> bytes = mesh->encode();
    ContractTypes2D::write(pieces, NavMesh2DClient::Piece{.data = std::as_bytes(std::span(bytes))});
}

NavMesh2DClient::Facts LentNavMesh2D::getFacts() noexcept {
    return {.settings = ContractTypes2D::toContract(mesh->getSettings()), .bounds = mesh->getBounds(), .tiles = static_cast<std::uint32_t>(mesh->getTileCount())};
}

void LentNavMesh2D::readAreas(HaylenSink areas) noexcept {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [this, areas] {
        for (const std::string& area : mesh->getAreas()) {
            ContractTypes2D::write(areas, NavMesh2DClient::Area{.name = area});
        }
    });
    // clang-format on
}

NavMesh2DClient::Counts LentNavMesh2D::getCounts() noexcept {
    return {
        .polygons = static_cast<std::uint32_t>(mesh->getPolygonCount()),
        .obstacles = static_cast<std::uint32_t>(mesh->getObstacleCount()),
        .links = static_cast<std::uint32_t>(mesh->getLinkCount()),
        .pendingTiles = static_cast<std::uint32_t>(mesh->getPendingTileCount()),
        .upToDate = mesh->isUpToDate(),
    };
}

NavMesh2DClient::Location LentNavMesh2D::findNearest(math::Vec2 point, const NavMesh2DClient::Query& query) {
    return ContractTypes2D::toContract(ask(query, [this, point](const NavMesh2D::QueryOptions& options) { return mesh->findNearest(point, options); }));
}

NavMesh2DClient::PathFacts LentNavMesh2D::findPath(math::Vec2 start, math::Vec2 goal, const NavMesh2DClient::Query& query, HaylenSink points) {
    const NavMesh2D::Path path = ask(query, [this, start, goal](const NavMesh2D::QueryOptions& options) { return mesh->findPath(start, goal, options); });
    for (std::size_t index = 0; index < path.points.size(); ++index) {
        ContractTypes2D::write(points, NavMesh2DClient::PathPoint{.position = path.points[index], .link = path.links[index]});
    }

    return {.status = ContractTypes2D::toEnum<NavMesh2DClient::PathStatus>(path.status), .length = path.length};
}

NavMesh2DClient::Hit LentNavMesh2D::raycast(math::Vec2 start, math::Vec2 end, const NavMesh2DClient::Query& query) {
    const std::optional<NavRayHit2D> hit = ask(query, [this, start, end](const NavMesh2D::QueryOptions& options) { return mesh->raycast(start, end, options); });
    if (!hit) {
        return {};
    }

    return {.hit = true, .point = hit->hit.point, .normal = hit->hit.normal, .distance = hit->hit.distance, .fraction = hit->hit.fraction, .polygon = hit->polygon};
}

NavMesh2DClient::Location LentNavMesh2D::moveAlongSurface(math::Vec2 start, math::Vec2 end, const NavMesh2DClient::Query& query) {
    return ContractTypes2D::toContract(ask(query, [this, start, end](const NavMesh2D::QueryOptions& options) { return mesh->moveAlongSurface(start, end, options); }));
}

NavMesh2DClient::WallHit LentNavMesh2D::findDistanceToWall(math::Vec2 point, float radius, const NavMesh2DClient::Query& query) {
    const std::optional<NavMesh2D::WallHit> wall = ask(query, [this, point, radius](const NavMesh2D::QueryOptions& options) { return mesh->findDistanceToWall(point, radius, options); });
    if (!wall) {
        return {};
    }

    return {.found = true, .distance = wall->distance, .position = wall->position, .normal = wall->normal};
}

NavMesh2DClient::Location LentNavMesh2D::findRandomPoint(std::uint64_t seed, const NavMesh2DClient::Query& query) {
    math::Random random(seed);
    return ContractTypes2D::toContract(ask(query, [this, &random](const NavMesh2D::QueryOptions& options) { return mesh->findRandomPoint(random, options); }));
}

NavMesh2DClient::Location LentNavMesh2D::findRandomPointAround(math::Vec2 center, float radius, std::uint64_t seed, const NavMesh2DClient::Query& query) {
    math::Random random(seed);
    return ContractTypes2D::toContract(ask(query, [this, center, radius, &random](const NavMesh2D::QueryOptions& options) { return mesh->findRandomPointAround(center, radius, random, options); }));
}

std::uint32_t LentNavMesh2D::addObstacle(const NavMesh2DClient::Obstacle& obstacle) {
    return core::ContractError::asInvalidResult([this, &obstacle] { return mesh->addObstacle(ContractTypes2D::fromContract(obstacle)); });
}

void LentNavMesh2D::setObstacle(std::uint32_t id, const NavMesh2DClient::Obstacle& obstacle) {
    core::ContractError::asInvalidResult([this, id, &obstacle] { mesh->setObstacle(id, ContractTypes2D::fromContract(obstacle)); });
}

bool LentNavMesh2D::removeObstacle(std::uint32_t id) {
    return core::ContractError::asInvalidResult([this, id] { return mesh->removeObstacle(id); });
}

// The points of the answer stay valid until the next `getObstacle`.
NavMesh2DClient::FoundObstacle LentNavMesh2D::getObstacle(std::uint32_t id) {
    const std::optional<NavObstacle2D> obstacle = core::ContractError::asInvalidResult([this, id] { return mesh->getObstacle(id); });
    if (!obstacle) {
        return {};
    }

    return {.found = true, .obstacle = ContractTypes2D::toContract(*obstacle, answeredPoints)};
}

std::uint32_t LentNavMesh2D::addLink(const Link2D& link) {
    return core::ContractError::asInvalidResult([this, &link] { return mesh->addLink(ContractTypes2D::fromContract(link)); });
}

bool LentNavMesh2D::removeLink(std::uint32_t id) {
    return core::ContractError::asInvalidResult([this, id] { return mesh->removeLink(id); });
}

// The area of the answer stays valid until the next `getLink`.
NavMesh2DClient::FoundLink LentNavMesh2D::getLink(std::uint32_t id) {
    std::optional<NavLink2D> link = core::ContractError::asInvalidResult([this, id] { return mesh->getLink(id); });
    if (!link) {
        return {};
    }

    answeredLink = std::move(*link);
    return {.found = true, .link = ContractTypes2D::toContract(answeredLink)};
}

void LentNavMesh2D::rebuild(const NavGeometry2D& geometry, math::Rect2D area) {
    // clang-format off
    core::ContractError::asInvalidResult([this, &geometry, area] {
        std::shared_ptr<const SourceGeometry2D> source = ContractTypes2D::fromContract(geometry);
        mesh->rebuild(std::move(source), area);
    });
    // clang-format on
}

void LentNavMesh2D::update() {
    mesh->update(jobs);
}

void LentNavMesh2D::whenUpToDate(HaylenCallback done) noexcept {
    platform::BoundaryGuard::run(__func__, [this, done] { mesh->whenUpToDate(settleWith(done), lifetime.getLifetime()); });
}

// The callback of the plugin is released once the mesh called it or the holder released the mesh, whichever comes first.
std::function<void(core::Result<void>)> LentNavMesh2D::settleWith(HaylenCallback done) {
    auto held = std::make_shared<core::ContractCallback>(done);
    // clang-format off
    return [held](const core::Result<void>& result) {
        const auto failure = core::ContractFailure::of(result);
        const HaylenNavigation2DNavMesh2DSettled arguments = NavMesh2DClient::Settled::toC({.code = failure.code, .message = failure.message});
        held->invoke(arguments.header);
    };
    // clang-format on
}

void LentNavMesh2D::readTriangles(HaylenSink triangles) noexcept {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [this, triangles] {
        const NavMesh2D::Triangles surface = mesh->getTriangles();
        for (std::size_t triangle = 0; triangle < surface.areas.size(); ++triangle) {
            const std::size_t corner = triangle * 3;
            ContractTypes2D::write(triangles, NavMesh2DClient::Triangle{.a = surface.corners[corner], .b = surface.corners[corner + 1], .c = surface.corners[corner + 2], .area = surface.areas[triangle]});
        }
    });
    // clang-format on
}

void LentNavMesh2D::drawDebug(debug::DebugDrawClient target) noexcept {
    platform::BoundaryGuard::run(__func__, [this, target] { mesh->debugDraw(target); });
}

Crowd2DClient LentNavMesh2D::createCrowd(const Crowd2DClient::Options& options) {
    std::shared_ptr<Crowd2D> crowd = core::ContractError::asInvalidResult([this, &options] { return std::make_shared<Crowd2D>(*mesh, ContractTypes2D::fromContract(options)); });
    return LentCrowd2D::lend(std::move(crowd), jobs);
}

void LentNavMesh2D::release() noexcept {
    delete this;
}

} // namespace haylen::navigation2d
