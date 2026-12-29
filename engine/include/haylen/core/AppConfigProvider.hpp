// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `565c69f8c4d26fbc3062b432aa9a2e664d2ad41e4e12cbd7927e2daddb401440`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/AppConfigClient.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.AppConfig`, whose object fills the table of the contract with the functions of the class.
class AppConfigProvider {
  public:
    virtual ~AppConfigProvider() = default;

    AppConfigProvider(const AppConfigProvider&) = delete;
    AppConfigProvider& operator=(const AppConfigProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] AppConfigClient getClient() noexcept {
        return AppConfigClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static AppConfigProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<AppConfigProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] AppConfigClient getInner() const noexcept {
        return AppConfigClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view getSettings(std::string_view plugin) noexcept = 0;
    [[nodiscard]] virtual std::string_view getSection(std::string_view name) noexcept = 0;

  protected:
    AppConfigProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenString getSettingsEntry(void* self, HaylenString plugin) noexcept {
        return core::ContractGuard::call({core::ContractChecks::Thread::Frame, AppConfigClient::kName, "getSettings", {}}, [&]() noexcept { return core::ContractValues::toC(static_cast<AppConfigProvider*>(self)->getSettings(core::ContractValues::fromC(plugin))); });
    }

    static HaylenString getSectionEntry(void* self, HaylenString name) noexcept {
        return core::ContractGuard::call({core::ContractChecks::Thread::Frame, AppConfigClient::kName, "getSection", {}}, [&]() noexcept { return core::ContractValues::toC(static_cast<AppConfigProvider*>(self)->getSection(core::ContractValues::fromC(name))); });
    }

    [[nodiscard]] static const HaylenCoreAppConfigTable& getTable() noexcept {
        static constexpr HaylenCoreAppConfigTable table{.getSettings = &AppConfigProvider::getSettingsEntry, .getSection = &AppConfigProvider::getSectionEntry};
        return table;
    }
};

} // namespace haylen::core
