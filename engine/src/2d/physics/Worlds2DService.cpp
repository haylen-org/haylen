#include "2d/physics/Worlds2DService.hpp"

#include <format>
#include <optional>
#include <utility>

#include "2d/physics/ContractTypes2D.hpp"
#include "2d/physics/ContractWorldHelper2D.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/2d/physics/World2D.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::physics2d {

Worlds2DService::Worlds2DService() = default;

Worlds2DService::~Worlds2DService() {
    stop();
}

void Worlds2DService::stop() noexcept {
    hooks.removeAll([](Hook hook) { endHook(hook); });
    helpers.removeAll([](Helper helper) { endHelper(helper); });
    worlds.clear();
    lifetimes = nullptr;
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
    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    const std::uint64_t id = found->addStepHook(ContractTypes2D::toEnum<World2D::StepPhase>(phase), [hook, world](float deltaSeconds) { hook.run(world, deltaSeconds); });

    const HaylenHandle handle = hooks.add({.world = found, .id = id, .ending = {}});
    hooks.find(handle)->ending = lifetime.onEnd([this, handle] { dropHook(handle); });
    return handle;
}

void Worlds2DService::removeStepHook(HaylenHandle hook) {
    if (hooks.find(hook) == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The step hook {} was removed or never added.", hook));
    }

    dropHook(hook);
}

HaylenHandle Worlds2DService::addHelper(HaylenHandle world, WorldHelper2DClient helper, HaylenOwner owner) {
    const std::shared_ptr<World2D> found = require(world);
    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    auto added = std::make_unique<ContractWorldHelper2D>(helper);
    found->addHelper(*added);

    const HaylenHandle handle = helpers.add({.world = found, .helper = std::move(added), .ending = {}});
    helpers.find(handle)->ending = lifetime.onEnd([this, handle] { dropHelper(handle); });
    return handle;
}

void Worlds2DService::removeHelper(HaylenHandle helper) {
    if (helpers.find(helper) == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The helper {} was removed or never added.", helper));
    }

    dropHelper(helper);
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
    std::optional<Hook> removed = hooks.remove(hook);
    if (removed) {
        endHook(*removed);
    }
}

void Worlds2DService::dropHelper(HaylenHandle helper) noexcept {
    std::optional<Helper> removed = helpers.remove(helper);
    if (removed) {
        endHelper(*removed);
    }
}

void Worlds2DService::endHook(Hook& hook) noexcept {
    hook.ending.disconnect();
    if (const std::shared_ptr<World2D> world = hook.world.lock(); world != nullptr && !world->isDestroyed()) {
        world->removeStepHook(hook.id);
    }
}

// The world lets the helper go before the helper ends.
void Worlds2DService::endHelper(Helper& helper) noexcept {
    helper.ending.disconnect();
    if (const std::shared_ptr<World2D> world = helper.world.lock(); world != nullptr && !world->isDestroyed()) {
        world->removeHelper(*helper.helper);
    }
}

} // namespace haylen::physics2d
