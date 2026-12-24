// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `c89b99cf49c61a4f2a202fd82e674cced53385c6d3d248358e1810f316de66f5`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/scenes/EffectFactoryClient.hpp"
#include "haylen/scenes/ScenesClient.hpp"
#include "haylen/scenes/TransitionClient.hpp"

namespace haylen::scenes {

// The base of an implementation of `haylen.scenes.EffectFactory`, whose object fills the table of the contract with the functions of the class.
class EffectFactoryProvider {
  public:
    virtual ~EffectFactoryProvider() = default;

    EffectFactoryProvider(const EffectFactoryProvider&) = delete;
    EffectFactoryProvider& operator=(const EffectFactoryProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] EffectFactoryClient getClient() noexcept {
        return EffectFactoryClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static EffectFactoryProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<EffectFactoryProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual TransitionClient make(const ScenesClient::EffectOptions& options) = 0;

  protected:
    EffectFactoryProvider() = default;

  private:
    static HaylenResult makeEntry(void* self, const HaylenScenesScenesEffectOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EffectFactoryClient::kName, "make", {{options == nullptr ? nullptr : &options->header, HAYLEN_SCENES_SCENES_EFFECT_OPTIONS_TYPE, "haylen.scenes.Scenes.EffectOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<EffectFactoryProvider*>(self)->getKnownChains(), EffectFactoryClient::kName, "make");
            *result = static_cast<EffectFactoryProvider*>(self)->make(ScenesClient::EffectOptions::fromC(*options)).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenScenesEffectFactoryTable& getTable() noexcept {
        static constexpr HaylenScenesEffectFactoryTable table{.make = &EffectFactoryProvider::makeEntry};
        return table;
    }
};

} // namespace haylen::scenes
