#include "scenes/EffectsService.hpp"

#include <stdexcept>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/scenes/TransitionClient.hpp"
#include "haylen/scenes/TransitionObject.hpp"

namespace haylen::scenes {

void EffectsService::start(core::LifetimesService& owners) {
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
    core::SceneManager::EffectFactory effects = [factory](const core::TransitionEffect::Options& options) { return make(factory, options); };
    try {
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

std::shared_ptr<core::TransitionEffect> EffectsService::make(EffectFactoryClient factory, const core::TransitionEffect::Options& options) {
    const TransitionClient made = factory.make({.direction = options.direction, .color = options.color, .next = nullptr});
    if (!made.isPresent()) {
        return nullptr;
    }

    const TransitionObject* lent = TransitionObject::find(made);
    if (lent == nullptr) {
        made.release();
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "A factory of an effect returned a transition that the engine did not lend, so the engine cannot draw it. Return a transition that a renderer or \"makeEffect\" of the engine lends.");
    }

    std::shared_ptr<core::TransitionEffect> effect = lent->getEffect();
    made.release();
    return effect;
}

core::ContractRegistry<EffectFactoryClient>& EffectsService::require() const {
    if (!registry) {
        throw std::logic_error("The scenes plugin has not started.");
    }

    return *registry;
}

} // namespace haylen::scenes
