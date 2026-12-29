// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `fcc1bd30a8556b21608286799f81462f580bed55a386a975d64b73092b649633`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/text/EffectClient.hpp"
#include "haylen/text/EffectsClient.hpp"

namespace haylen::text {

// The base of an implementation of `haylen.text.Effects`, whose object fills the table of the contract with the functions of the class.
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

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] EffectsClient getInner() const noexcept {
        return EffectsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, EffectClient effect, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle effect) = 0;

  protected:
    EffectsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject effect, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EffectsClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<EffectClient>(effect, EffectsClient::kName, "add", "effect");
            haylen::core::ContractArguments::requireOwner(owner, EffectsClient::kName, "add", "owner");
            *result = static_cast<EffectsProvider*>(self)->add(haylen::core::ContractValues::fromC(name), EffectClient(effect), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle effect, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EffectsClient::kName, "remove", {}}, [&] { static_cast<EffectsProvider*>(self)->remove(effect); });
    }

    [[nodiscard]] static const HaylenTextEffectsTable& getTable() noexcept {
        static constexpr HaylenTextEffectsTable table{.add = &EffectsProvider::addEntry, .remove = &EffectsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::text
