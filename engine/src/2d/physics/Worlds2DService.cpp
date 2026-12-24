#include "2d/physics/Worlds2DService.hpp"

#include <utility>
#include <vector>

#include "2d/nodes/NodeKeys2D.hpp"
#include "2d/physics/ContractWorldHelper2D.hpp"
#include "2d/physics/Shapes2DService.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/Physics2DPlugin.hpp"
#include "haylen/2d/physics/QueryFilter2D.hpp"
#include "haylen/2d/physics/Worlds2DClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"

namespace haylen::physics2d {

Worlds2DService::Worlds2DService(Physics2DPlugin& owner, Shapes2DService& lender) noexcept : plugin(owner), shapes(lender) {}

Worlds2DService::~Worlds2DService() {
    stop();
}

void Worlds2DService::start(core::Engine& engine, core::LifetimesClient lifetimes) {
    WorldsService::start(engine);
    helperEntries = std::make_unique<core::ContractRegistry<WorldHelper2DClient>>(Worlds2DClient::kName, lifetimes);
    helperEntries->setLeaving([this](HaylenHandle helper) { dropHelper(helper); });
}

void Worlds2DService::stop() noexcept {
    helperEntries.reset();
    while (!helpers.empty()) {
        dropHelper(helpers.begin()->first);
    }

    WorldsService::stop();
}

void Worlds2DService::queryCircle(HaylenHandle world, math::Vec2 center, float radius, const Simulation2DClient::QueryFilter& filter, HaylenSink bodies) {
    query(world, filter, bodies, [center, radius](World2D& asked, std::vector<Body2D>& found, const QueryFilter2D& resolved) { asked.queryCircle({.center = center, .radius = radius}, found, resolved); });
}

void Worlds2DService::queryRect(HaylenHandle world, math::Rect2D area, const Simulation2DClient::QueryFilter& filter, HaylenSink bodies) {
    query(world, filter, bodies, [area](World2D& asked, std::vector<Body2D>& found, const QueryFilter2D& resolved) { asked.queryRect(area, found, resolved); });
}

void Worlds2DService::pick(HaylenHandle world, math::Vec2 point, float radius, const Simulation2DClient::QueryFilter& filter, HaylenSink bodies) {
    query(world, filter, bodies, [point, radius](World2D& asked, std::vector<Body2D>& found, const QueryFilter2D& resolved) { asked.pick(point, radius, found, resolved); });
}

HaylenHandle Worlds2DService::addHelper(HaylenHandle world, WorldHelper2DClient helper, HaylenOwner owner) {
    const std::shared_ptr<World2D> found = require(world);
    auto added = std::make_unique<ContractWorldHelper2D>(helper);
    const HaylenHandle handle = helperEntries->add(helper, owner);
    found->addHelper(*added);
    helpers.emplace(handle, Helper{.world = found, .helper = std::move(added)});
    return handle;
}

void Worlds2DService::removeHelper(HaylenHandle helper) {
    helperEntries->remove(helper);
}

std::shared_ptr<World2D> Worlds2DService::getWorldOfTree(std::uint64_t tree) {
    const std::shared_ptr<nodes2d::NodeTree2D> wanted = nodes2d::NodeKeys2D::requireTree(getEngine(), tree);
    std::shared_ptr<World2D> found;
    // clang-format off
    getEngine().getService<nodes::NodesPlugin>().forEachWorld([&](nodes::World& world) {
        if (world.findTree(nodes::Dimension::TwoD) == wanted) {
            found = plugin.getWorld(world);
        }
    });
    // clang-format on
    return found;
}

std::shared_ptr<const CollisionShape2D> Worlds2DService::requireShape(HaylenHandle shape) const {
    return shapes.require(shape);
}

// The world lets the helper go before the helper ends.
void Worlds2DService::dropHelper(HaylenHandle helper) noexcept {
    const auto found = helpers.find(helper);
    if (found == helpers.end()) {
        return;
    }

    const Helper leaving = std::move(found->second);
    helpers.erase(found);
    if (const std::shared_ptr<World2D> world = leaving.world.lock(); world != nullptr && !world->isDestroyed()) {
        world->removeHelper(*leaving.helper);
    }
}

} // namespace haylen::physics2d
