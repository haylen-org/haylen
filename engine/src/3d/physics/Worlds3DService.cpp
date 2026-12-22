#include "3d/physics/Worlds3DService.hpp"

#include <format>
#include <optional>
#include <utility>

#include "3d/physics/ContractTypes3D.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/3d/physics/World.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::physics3d {

Worlds3DService::Worlds3DService() = default;

Worlds3DService::~Worlds3DService() {
    stop();
}

void Worlds3DService::stop() noexcept {
    hooks.removeAll([](Hook hook) { endHook(hook); });
    worlds.clear();
    lifetimes = nullptr;
}

void Worlds3DService::add(const std::shared_ptr<World>& world) {
    worlds.removeIf([](const std::weak_ptr<World>& known) { return known.expired(); });
    static_cast<void>(worlds.add(world));
}

void Worlds3DService::destroyWorlds(std::string_view backend) {
    // clang-format off
    worlds.forEach([backend](HaylenHandle, const std::weak_ptr<World>& known) {
        const std::shared_ptr<World> world = known.lock();
        if (world != nullptr && !world->isDestroyed() && world->getBackendName() == backend) {
            world->destroy();
        }
    });
    // clang-format on
}

void Worlds3DService::listWorlds(HaylenSink sink) noexcept {
    // clang-format off
    worlds.forEach([sink](HaylenHandle handle, const std::weak_ptr<World>& known) {
        const std::shared_ptr<World> world = known.lock();
        if (world != nullptr && !world->isDestroyed()) {
            ContractTypes3D::write(sink, Worlds3DClient::World{.world = handle, .backend = world->getBackendName()});
        }
    });
    // clang-format on
}

// The hook runs on the thread that steps the world, and a failure of the plugin fails the step, as a hook of the engine does.
HaylenHandle Worlds3DService::addStepHook(HaylenHandle world, Worlds3DClient::StepPhase phase, StepHook3DClient hook, HaylenOwner owner) {
    const std::shared_ptr<World> found = require(world);
    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    const std::uint64_t id = found->addStepHook(ContractTypes3D::toEnum<World::StepPhase>(phase), [hook, world](float deltaSeconds) { hook.run(world, deltaSeconds); });

    const HaylenHandle handle = hooks.add({.world = found, .id = id, .ending = {}});
    hooks.find(handle)->ending = lifetime.onEnd([this, handle] { dropHook(handle); });
    return handle;
}

void Worlds3DService::removeStepHook(HaylenHandle hook) {
    if (hooks.find(hook) == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The step hook {} was removed or never added.", hook));
    }

    dropHook(hook);
}

std::shared_ptr<World> Worlds3DService::require(HaylenHandle world) const {
    const std::weak_ptr<World>* known = worlds.find(world);
    std::shared_ptr<World> found = known == nullptr ? nullptr : known->lock();
    if (found == nullptr || found->isDestroyed()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The 3D physics world {} ended, or the plugin never made it.", world));
    }

    return found;
}

void Worlds3DService::dropHook(HaylenHandle hook) noexcept {
    std::optional<Hook> removed = hooks.remove(hook);
    if (removed) {
        endHook(*removed);
    }
}

void Worlds3DService::endHook(Hook& hook) noexcept {
    hook.ending.disconnect();
    if (const std::shared_ptr<World> world = hook.world.lock(); world != nullptr && !world->isDestroyed()) {
        world->removeStepHook(hook.id);
    }
}

} // namespace haylen::physics3d
