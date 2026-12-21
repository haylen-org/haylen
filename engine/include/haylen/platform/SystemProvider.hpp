// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `3092b87d54bb5c3e2e21d5206889b18cfc41afdad580cd818ae85a856e6ab323`.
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

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view getName() noexcept = 0;
    [[nodiscard]] virtual SystemClient::Info getInfo() = 0;
    [[nodiscard]] virtual bool hasPointerDevice() noexcept = 0;
    [[nodiscard]] virtual bool hasKeyRepeats() noexcept = 0;

  protected:
    SystemProvider() = default;

  private:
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

    [[nodiscard]] static const HaylenPlatformSystemTable& getTable() noexcept {
        static constexpr HaylenPlatformSystemTable table{.getName = &SystemProvider::getNameEntry, .getInfo = &SystemProvider::getInfoEntry, .hasPointerDevice = &SystemProvider::hasPointerDeviceEntry, .hasKeyRepeats = &SystemProvider::hasKeyRepeatsEntry};
        return table;
    }
};

} // namespace haylen::platform
