// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `747c6df4710159d4b4e10bb9557dccca7a96274656cc8ad16a19c5fb3008d4db`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/SystemClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.System`, whose object fills the table of the contract with the functions of the class.
class SystemProvider {
  public:
    virtual ~SystemProvider() = default;

    SystemProvider(const SystemProvider&) = delete;
    SystemProvider& operator=(const SystemProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SystemClient getClient() noexcept {
        return SystemClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SystemProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SystemProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] SystemClient getInner() const noexcept {
        return SystemClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view getName() noexcept = 0;
    [[nodiscard]] virtual SystemClient::Info getInfo() = 0;
    [[nodiscard]] virtual bool hasPointerDevice() noexcept = 0;
    [[nodiscard]] virtual bool hasKeyRepeats() noexcept = 0;
    [[nodiscard]] virtual bool hasEdgeBack() noexcept = 0;

  protected:
    SystemProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenString getNameEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<SystemProvider*>(self)->getName()); });
    }

    static HaylenResult getInfoEntry(void* self, HaylenPlatformSystemInfo* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = SystemClient::Info::toC(static_cast<SystemProvider*>(self)->getInfo()); });
    }

    static bool hasPointerDeviceEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SystemClient::kName, "hasPointerDevice", {}}, [&]() noexcept { return static_cast<SystemProvider*>(self)->hasPointerDevice(); });
    }

    static bool hasKeyRepeatsEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SystemClient::kName, "hasKeyRepeats", {}}, [&]() noexcept { return static_cast<SystemProvider*>(self)->hasKeyRepeats(); });
    }

    static bool hasEdgeBackEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SystemClient::kName, "hasEdgeBack", {}}, [&]() noexcept { return static_cast<SystemProvider*>(self)->hasEdgeBack(); });
    }

    [[nodiscard]] static const HaylenPlatformSystemTable& getTable() noexcept {
        static constexpr HaylenPlatformSystemTable table{.getName = &SystemProvider::getNameEntry, .getInfo = &SystemProvider::getInfoEntry, .hasPointerDevice = &SystemProvider::hasPointerDeviceEntry, .hasKeyRepeats = &SystemProvider::hasKeyRepeatsEntry, .hasEdgeBack = &SystemProvider::hasEdgeBackEntry};
        return table;
    }
};

} // namespace haylen::platform
