// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `1b69459c4ffd55dbebbb1e533ae14bfbc057e0b6e017985c18dde1a3232d9d39`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/input/InputDevice.hpp"
#include "haylen/input/SettingsClient.hpp"

namespace haylen::input {

// The base of an implementation of `haylen.input.Settings`, whose object fills the table of the contract with the functions of the class.
class SettingsProvider {
  public:
    virtual ~SettingsProvider() = default;

    SettingsProvider(const SettingsProvider&) = delete;
    SettingsProvider& operator=(const SettingsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SettingsClient getClient() noexcept {
        return SettingsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SettingsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SettingsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] SettingsClient getInner() const noexcept {
        return SettingsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(const SettingsClient::Values& values, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle values) = 0;
    [[nodiscard]] virtual SettingsClient::Values getValues() noexcept = 0;
    [[nodiscard]] virtual InputDevice getLastDevice() noexcept = 0;

  protected:
    SettingsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, const HaylenInputSettingsValues* values, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SettingsClient::kName, "add", {{values == nullptr ? nullptr : &values->header, HAYLEN_INPUT_SETTINGS_VALUES_TYPE, "haylen.input.Settings.Values"}}}, [&] {
            haylen::core::ContractChain::requireKnown(values->header.next, static_cast<SettingsProvider*>(self)->getKnownChains(), SettingsClient::kName, "add");
            haylen::core::ContractArguments::requireOwner(owner, SettingsClient::kName, "add", "owner");
            *result = static_cast<SettingsProvider*>(self)->add(SettingsClient::Values::fromC(*values), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle values, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SettingsClient::kName, "remove", {}}, [&] { static_cast<SettingsProvider*>(self)->remove(values); });
    }

    static void getValuesEntry(void* self, HaylenInputSettingsValues* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SettingsClient::kName, "getValues", {}}, [&]() noexcept { *result = SettingsClient::Values::toC(static_cast<SettingsProvider*>(self)->getValues()); });
    }

    static uint32_t getLastDeviceEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SettingsClient::kName, "getLastDevice", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<SettingsProvider*>(self)->getLastDevice()); });
    }

    [[nodiscard]] static const HaylenInputSettingsTable& getTable() noexcept {
        static constexpr HaylenInputSettingsTable table{.add = &SettingsProvider::addEntry, .remove = &SettingsProvider::removeEntry, .getValues = &SettingsProvider::getValuesEntry, .getLastDevice = &SettingsProvider::getLastDeviceEntry};
        return table;
    }
};

} // namespace haylen::input
