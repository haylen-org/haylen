// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `cd64a8aa8b76fc25bbb34240ca044c6fab6efb806bc7927e7ece96335c578609`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Rect2D.hpp"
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

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SystemDisplaysProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SystemDisplaysProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] SystemDisplaysClient getInner() const noexcept {
        return SystemDisplaysClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual SystemDisplaysClient::List getDisplays() = 0;
    [[nodiscard]] virtual std::string_view getWindowDisplayId() = 0;
    [[nodiscard]] virtual bool hasUnlistedDisplays() noexcept = 0;
    virtual void requestEveryScreen(HaylenCallback answer) = 0;
    [[nodiscard]] virtual haylen::math::Rect2D getWindowFrame() = 0;

  protected:
    SystemDisplaysProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult getDisplaysEntry(void* self, HaylenPlatformSystemDisplaysList* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SystemDisplaysClient::kName, "getDisplays", {}}, [&] { *result = SystemDisplaysClient::List::toC(static_cast<SystemDisplaysProvider*>(self)->getDisplays()); });
    }

    static HaylenResult getWindowDisplayIdEntry(void* self, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SystemDisplaysClient::kName, "getWindowDisplayId", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<SystemDisplaysProvider*>(self)->getWindowDisplayId()); });
    }

    static bool hasUnlistedDisplaysEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SystemDisplaysClient::kName, "hasUnlistedDisplays", {}}, [&]() noexcept { return static_cast<SystemDisplaysProvider*>(self)->hasUnlistedDisplays(); });
    }

    static HaylenResult requestEveryScreenEntry(void* self, HaylenCallback answer, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SystemDisplaysClient::kName, "requestEveryScreen", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<SystemDisplaysProvider*>(self)->requestEveryScreen(answer);
        });
        // clang-format on
    }

    static HaylenResult getWindowFrameEntry(void* self, HaylenRect* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SystemDisplaysClient::kName, "getWindowFrame", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<SystemDisplaysProvider*>(self)->getWindowFrame()); });
    }

    [[nodiscard]] static const HaylenPlatformSystemDisplaysTable& getTable() noexcept {
        static constexpr HaylenPlatformSystemDisplaysTable table{.getDisplays = &SystemDisplaysProvider::getDisplaysEntry, .getWindowDisplayId = &SystemDisplaysProvider::getWindowDisplayIdEntry, .hasUnlistedDisplays = &SystemDisplaysProvider::hasUnlistedDisplaysEntry, .requestEveryScreen = &SystemDisplaysProvider::requestEveryScreenEntry, .getWindowFrame = &SystemDisplaysProvider::getWindowFrameEntry};
        return table;
    }
};

} // namespace haylen::platform
