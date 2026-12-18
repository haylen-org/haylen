// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `0d6e756e41408f586ec0d291f73aec2873af048ac8d3c0311c5201957b6fc0df`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/platform/SystemDisplaysClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.SystemDisplays`, whose object fills the table of the contract with the functions of the class.
class SystemDisplaysProvider {
  public:
    virtual ~SystemDisplaysProvider() = default;

    SystemDisplaysProvider(const SystemDisplaysProvider&) = delete;
    SystemDisplaysProvider& operator=(const SystemDisplaysProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SystemDisplaysClient getClient() noexcept {
        return SystemDisplaysClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual SystemDisplaysClient::List getDisplays() = 0;
    [[nodiscard]] virtual std::string_view getWindowDisplayId() = 0;
    [[nodiscard]] virtual bool hasUnlistedDisplays() noexcept = 0;
    virtual void requestEveryScreen(HaylenCallback answer) = 0;
    [[nodiscard]] virtual math::Rect getWindowFrame() = 0;

  protected:
    SystemDisplaysProvider() = default;

  private:
    static HaylenResult getDisplaysEntry(void* self, HaylenPlatformSystemDisplaysList* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SystemDisplaysClient::kName, "getDisplays", {}}, [&] { *result = SystemDisplaysClient::List::toC(static_cast<SystemDisplaysProvider*>(self)->getDisplays()); });
    }

    static HaylenResult getWindowDisplayIdEntry(void* self, HaylenString* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SystemDisplaysClient::kName, "getWindowDisplayId", {}}, [&] { *result = core::ContractValues::toC(static_cast<SystemDisplaysProvider*>(self)->getWindowDisplayId()); });
    }

    static bool hasUnlistedDisplaysEntry(void* self) noexcept {
        return core::ContractGuard::call({core::ContractChecks::Thread::Frame, SystemDisplaysClient::kName, "hasUnlistedDisplays", {}}, [&]() noexcept { return static_cast<SystemDisplaysProvider*>(self)->hasUnlistedDisplays(); });
    }

    static HaylenResult requestEveryScreenEntry(void* self, HaylenCallback answer, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SystemDisplaysClient::kName, "requestEveryScreen", {}}, [&] { static_cast<SystemDisplaysProvider*>(self)->requestEveryScreen(answer); });
    }

    static HaylenResult getWindowFrameEntry(void* self, HaylenRect* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SystemDisplaysClient::kName, "getWindowFrame", {}}, [&] { *result = core::ContractValues::toC(static_cast<SystemDisplaysProvider*>(self)->getWindowFrame()); });
    }

    [[nodiscard]] static const HaylenPlatformSystemDisplaysTable& getTable() noexcept {
        static constexpr HaylenPlatformSystemDisplaysTable table{.getDisplays = &SystemDisplaysProvider::getDisplaysEntry, .getWindowDisplayId = &SystemDisplaysProvider::getWindowDisplayIdEntry, .hasUnlistedDisplays = &SystemDisplaysProvider::hasUnlistedDisplaysEntry, .requestEveryScreen = &SystemDisplaysProvider::requestEveryScreenEntry, .getWindowFrame = &SystemDisplaysProvider::getWindowFrameEntry};
        return table;
    }
};

} // namespace haylen::platform
