#include "scenes/EffectsService.hpp"

#include <stdexcept>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/BuiltInName.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/scenes/TransitionClient.hpp"
#include "haylen/scenes/TransitionObject.hpp"

namespace haylen::scenes {

void EffectsService::start(core::Engine& owner, core::LifetimesService& owners) {
    engine = &owner;
    lifetimes = &owners;
    registry = std::make_unique<core::ContractRegistry<EffectFactoryClient>>(EffectsClient::kName, owners.getClient());
    // clang-format off
    registry->setLeaving([this](HaylenHandle handle) {
        const auto found = named.find(handle);
        if (found != named.end()) {
            found->second.disconnect();
            named.erase(found);
        }
    });
    // clang-format on
}

void EffectsService::stop() noexcept {
    registry.reset();
    for (auto& [handle, connection] : named) {
        connection.disconnect();
    }

    named.clear();
}

// The name joins the scene manager once the registry holds the factory, and a name that the manager refuses takes the factory out again.
HaylenHandle EffectsService::add(std::string_view name, EffectFactoryClient factory, HaylenOwner owner) {
    const HaylenHandle handle = require().add(factory, owner);
    core::SceneManager::EffectFactory effects = [&drawing = *engine, factory](const core::TransitionEffect::Options& options) { return make(drawing, factory, options); };
    try {
        core::BuiltInName::refuse(name);
        named.emplace(handle, stack.addEffect(std::string(name), std::move(effects), lifetimes->toLifetime(owner)));
    } catch (const std::invalid_argument& failure) {
        require().remove(handle);
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    return handle;
}

void EffectsService::remove(HaylenHandle factory) {
    require().remove(factory);
}

std::shared_ptr<core::TransitionEffect> EffectsService::make(core::Engine& engine, EffectFactoryClient factory, const core::TransitionEffect::Options& options) {
    const TransitionClient made = factory.make({.direction = options.direction, .color = options.color, .next = nullptr});
    return made.isPresent() ? TransitionObject::takeEffect(engine, made) : nullptr;
}

core::ContractRegistry<EffectFactoryClient>& EffectsService::require() const {
    if (!registry) {
        throw std::logic_error("The scenes plugin has not started.");
    }

    return *registry;
}

} // namespace haylen::scenes
