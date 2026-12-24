// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `d436f59ffe471edc899f6260aea9ae0bc69d2bbaa06d4db8bf29a0c3ad56a78c`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/scenes/EffectFactoryClient.hpp"
#include "haylen/scenes/EffectsClient.hpp"

namespace haylen::scenes {

// The base of an implementation of `haylen.scenes.Effects`, whose object fills the table of the contract with the functions of the class.
class EffectsProvider {
  public:
    virtual ~EffectsProvider() = default;

    EffectsProvider(const EffectsProvider&) = delete;
    EffectsProvider& operator=(const EffectsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] EffectsClient getClient() noexcept {
        return EffectsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static EffectsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<EffectsProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, EffectFactoryClient factory, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle factory) = 0;

  protected:
    EffectsProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject factory, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EffectsClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<EffectFactoryClient>(factory, EffectsClient::kName, "add", "factory");
            haylen::core::ContractArguments::requireOwner(owner, EffectsClient::kName, "add", "owner");
            *result = static_cast<EffectsProvider*>(self)->add(haylen::core::ContractValues::fromC(name), EffectFactoryClient(factory), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle factory, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EffectsClient::kName, "remove", {}}, [&] { static_cast<EffectsProvider*>(self)->remove(factory); });
    }

    [[nodiscard]] static const HaylenScenesEffectsTable& getTable() noexcept {
        static constexpr HaylenScenesEffectsTable table{.add = &EffectsProvider::addEntry, .remove = &EffectsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::scenes
