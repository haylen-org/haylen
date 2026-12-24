#include "nodes/WorldsService.hpp"

#include <format>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/nodes/NodeKeys.hpp"
#include "haylen/nodes/NodesPlugin.hpp"

namespace haylen::nodes {

void WorldsService::start(core::Engine& owner) {
    engine = &owner;
    type = owner.getTypes().add<World>().getId();
}

HaylenHandle WorldsService::create(HaylenOwner owner, const WorldsClient::Options& options) {
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    std::shared_ptr<World> world = plugin.createWorld();
    world->setPaused(options.paused);
    return entries.add({.world = std::move(world), .made = true}, lifetime);
}

void WorldsService::release(HaylenHandle world) {
    entries.remove(world, std::format("The world {} of nodes", world));
}

std::uint64_t WorldsService::getTree(HaylenHandle world, std::uint32_t dimension) {
    return NodeKeys::getTree(require(world), dimension);
}

void WorldsService::pause(HaylenHandle world) {
    setPaused(world, true);
}

void WorldsService::resume(HaylenHandle world) {
    setPaused(world, false);
}

bool WorldsService::isPaused(HaylenHandle world) {
    return require(world).isPaused();
}

HaylenInstance WorldsService::getInstance(HaylenHandle world) {
    return {.type = type, .pointer = &require(world)};
}

HaylenHandle WorldsService::fromInstance(HaylenInstance instance, HaylenOwner owner) {
    if (instance.pointer == nullptr || instance.type != type) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The object is no world of nodes. Pass an object of the registered type \"World\", such as the world of a scene.");
    }

    World& world = *static_cast<World*>(instance.pointer);
    if (world.isDestroyed()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, "The world is destroyed, so nothing can share it anymore. Use the world of a scene that runs, or make a new one.");
    }

    return entries.add({.world = world.shared_from_this(), .made = false}, engine->getKernel().getLifetimes().toLifetime(owner));
}

World& WorldsService::require(HaylenHandle world) const {
    const Entry* found = entries.find(world);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The world {} of nodes was released or its owner ended.", world));
    }

    if (found->world->isDestroyed()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The world {} of nodes is destroyed, such as the world of a scene that unloaded. Release its handle.", world));
    }

    return *found->world;
}

void WorldsService::setPaused(HaylenHandle world, bool value) {
    World& paused = require(world);
    if (!entries.find(world)->made) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The world {} of nodes belongs to a scene, a script or another plugin, which pauses it. Pause only the worlds that \"Worlds.create\" made.", world));
    }

    paused.setPaused(value);
}

void WorldsService::leave(const Entry& entry) const {
    if (entry.made) {
        engine->runReporting([&entry] { entry.world->destroy(); });
    }
}

} // namespace haylen::nodes
