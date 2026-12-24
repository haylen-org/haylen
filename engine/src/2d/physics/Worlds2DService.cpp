#include "2d/physics/Worlds2DService.hpp"

#include <format>
#include <utility>

#include "2d/physics/ContractTypes2D.hpp"
#include "2d/physics/ContractWorldHelper2D.hpp"
#include "haylen/2d/physics/World2D.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::physics2d {

Worlds2DService::Worlds2DService() = default;

Worlds2DService::~Worlds2DService() {
    stop();
}

void Worlds2DService::start(core::LifetimesClient lifetimes) {
    hookEntries = std::make_unique<core::ContractRegistry<StepHook2DClient>>(Worlds2DClient::kName, lifetimes);
    hookEntries->setLeaving([this](HaylenHandle hook) { dropHook(hook); });
    helperEntries = std::make_unique<core::ContractRegistry<WorldHelper2DClient>>(Worlds2DClient::kName, lifetimes);
    helperEntries->setLeaving([this](HaylenHandle helper) { dropHelper(helper); });
}

void Worlds2DService::stop() noexcept {
    hookEntries.reset();
    while (!hooks.empty()) {
        dropHook(hooks.begin()->first);
    }

    helperEntries.reset();
    while (!helpers.empty()) {
        dropHelper(helpers.begin()->first);
    }

    worlds.clear();
}

void Worlds2DService::add(const std::shared_ptr<World2D>& world) {
    worlds.removeIf([](const std::weak_ptr<World2D>& known) { return known.expired(); });
    static_cast<void>(worlds.add(world));
}

void Worlds2DService::destroyWorlds(std::string_view backend) {
    // clang-format off
    worlds.forEach([backend](HaylenHandle, const std::weak_ptr<World2D>& known) {
        const std::shared_ptr<World2D> world = known.lock();
        if (world != nullptr && !world->isDestroyed() && world->getBackendName() == backend) {
            world->destroy();
        }
    });
    // clang-format on
}

void Worlds2DService::listWorlds(HaylenSink sink) noexcept {
    // clang-format off
    worlds.forEach([sink](HaylenHandle handle, const std::weak_ptr<World2D>& known) {
        const std::shared_ptr<World2D> world = known.lock();
        if (world != nullptr && !world->isDestroyed()) {
            ContractTypes2D::write(sink, Worlds2DClient::World{.world = handle, .backend = world->getBackendName()});
        }
    });
    // clang-format on
}

// The hook runs on the thread that steps the world, and a failure of the plugin fails the step, as a hook of the engine does.
HaylenHandle Worlds2DService::addStepHook(HaylenHandle world, Worlds2DClient::StepPhase phase, StepHook2DClient hook, HaylenOwner owner) {
    const std::shared_ptr<World2D> found = require(world);
    const World2D::StepPhase when = ContractTypes2D::toEnum<World2D::StepPhase>(phase);
    const HaylenHandle handle = hookEntries->add(hook, owner);
    hooks.emplace(handle, found->addStepHook(when, [hook, world](float deltaSeconds) { hook.run(world, deltaSeconds); }));
    return handle;
}

void Worlds2DService::removeStepHook(HaylenHandle hook) {
    hookEntries->remove(hook);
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

std::shared_ptr<World2D> Worlds2DService::require(HaylenHandle world) const {
    const std::weak_ptr<World2D>* known = worlds.find(world);
    std::shared_ptr<World2D> found = known == nullptr ? nullptr : known->lock();
    if (found == nullptr || found->isDestroyed()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The 2D physics world {} ended, or the plugin never made it.", world));
    }

    return found;
}

void Worlds2DService::dropHook(HaylenHandle hook) noexcept {
    const auto found = hooks.find(hook);
    if (found == hooks.end()) {
        return;
    }

    core::Connection leaving = std::move(found->second);
    hooks.erase(found);
    leaving.disconnect();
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
