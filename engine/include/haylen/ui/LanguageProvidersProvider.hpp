// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `31b4e0be780945e42dd8ec665a84657eab4768c748920e5a6a0b951d6bc284c3`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/ui/LanguageProviderClient.hpp"
#include "haylen/ui/LanguageProvidersClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.LanguageProviders`, whose object fills the table of the contract with the functions of the class.
class LanguageProvidersProvider {
  public:
    virtual ~LanguageProvidersProvider() = default;

    LanguageProvidersProvider(const LanguageProvidersProvider&) = delete;
    LanguageProvidersProvider& operator=(const LanguageProvidersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] LanguageProvidersClient getClient() noexcept {
        return LanguageProvidersClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static LanguageProvidersProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<LanguageProvidersProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] LanguageProvidersClient getInner() const noexcept {
        return LanguageProvidersClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view language, LanguageProviderClient provider, const LanguageProviderClient::Capabilities& capabilities, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle provider) = 0;

  protected:
    LanguageProvidersProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString language, HaylenObject provider, const HaylenUiLanguageProviderCapabilities* capabilities, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LanguageProvidersClient::kName, "add", {{capabilities == nullptr ? nullptr : &capabilities->header, HAYLEN_UI_LANGUAGE_PROVIDER_CAPABILITIES_TYPE, "haylen.ui.LanguageProvider.Capabilities"}}}, [&] {
            haylen::core::ContractChain::requireKnown(capabilities->header.next, static_cast<LanguageProvidersProvider*>(self)->getKnownChains(), LanguageProvidersClient::kName, "add");
            haylen::core::ContractArguments::requireWhole<LanguageProviderClient>(provider, LanguageProvidersClient::kName, "add", "provider");
            haylen::core::ContractArguments::requireOwner(owner, LanguageProvidersClient::kName, "add", "owner");
            *result = static_cast<LanguageProvidersProvider*>(self)->add(haylen::core::ContractValues::fromC(language), LanguageProviderClient(provider), LanguageProviderClient::Capabilities::fromC(*capabilities), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle provider, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LanguageProvidersClient::kName, "remove", {}}, [&] { static_cast<LanguageProvidersProvider*>(self)->remove(provider); });
    }

    [[nodiscard]] static const HaylenUiLanguageProvidersTable& getTable() noexcept {
        static constexpr HaylenUiLanguageProvidersTable table{.add = &LanguageProvidersProvider::addEntry, .remove = &LanguageProvidersProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::ui
