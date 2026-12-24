#pragma once

#include <map>
#include <memory>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ContractRegistry.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/TransitionEffect.hpp"
#include "haylen/scenes/EffectFactoryClient.hpp"
#include "haylen/scenes/EffectsClient.hpp"
#include "haylen/scenes/EffectsProvider.hpp"

namespace haylen::core {
class Engine;
class LifetimesService;
class SceneManager;
} // namespace haylen::core

namespace haylen::scenes {

// The provider of `haylen.scenes.Effects`, which names the factories of effects that plugins and scripts add in the scene manager, so a change asks for their effects by name as it asks for the effects of the renderers.
class EffectsService final : public EffectsProvider {
  public:
    explicit EffectsService(core::SceneManager& manager) noexcept : stack(manager) {}

    // Takes the engine, in whose frames the effects draw, and the owners of the kernel once the engine starts the plugin.
    void start(core::Engine& owner, core::LifetimesService& owners);

    // Removes every effect, which the stop of the plugin needs.
    void stop() noexcept;

    [[nodiscard]] HaylenHandle add(std::string_view name, EffectFactoryClient factory, HaylenOwner owner) override;
    void remove(HaylenHandle factory) override;

  private:
    // Makes the effect of a factory, which plays the transition that the factory returned, or returns nothing while the factory makes none.
    [[nodiscard]] static std::shared_ptr<core::TransitionEffect> make(core::Engine& engine, EffectFactoryClient factory, const core::TransitionEffect::Options& options);

    [[nodiscard]] core::ContractRegistry<EffectFactoryClient>& require() const;

    core::SceneManager& stack;
    core::Engine* engine = nullptr;
    core::LifetimesService* lifetimes = nullptr;
    std::unique_ptr<core::ContractRegistry<EffectFactoryClient>> registry;
    std::map<HaylenHandle, core::Connection> named;
};

} // namespace haylen::scenes
