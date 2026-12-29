// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `d4b2353519aa75fe112e134e2f87d64bc64e23b140ef08911ec266ec7deaf9d1`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/NativeCallsClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.NativeCalls`, whose object fills the table of the contract with the functions of the class.
class NativeCallsProvider {
  public:
    virtual ~NativeCallsProvider() = default;

    NativeCallsProvider(const NativeCallsProvider&) = delete;
    NativeCallsProvider& operator=(const NativeCallsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] NativeCallsClient getClient() noexcept {
        return NativeCallsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static NativeCallsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<NativeCallsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] NativeCallsClient getInner() const noexcept {
        return NativeCallsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual NativeCallsClient::Plugins getPlugins() = 0;
    virtual void dispatch(const NativeCallsClient::Call& call) = 0;
    virtual void cancel(std::uint64_t id) = 0;
    virtual void reportError(std::string_view report) = 0;
    virtual void deliver(std::string_view event, std::string_view payload) = 0;

  protected:
    NativeCallsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult getPluginsEntry(void* self, HaylenPlatformNativeCallsPlugins* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NativeCallsClient::kName, "getPlugins", {}}, [&] { *result = NativeCallsClient::Plugins::toC(static_cast<NativeCallsProvider*>(self)->getPlugins()); });
    }

    static HaylenResult dispatchEntry(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NativeCallsClient::kName, "dispatch", {{call == nullptr ? nullptr : &call->header, HAYLEN_PLATFORM_NATIVE_CALLS_CALL_TYPE, "haylen.platform.NativeCalls.Call"}}}, [&] {
            haylen::core::ContractChain::requireKnown(call->header.next, static_cast<NativeCallsProvider*>(self)->getKnownChains(), NativeCallsClient::kName, "dispatch");
            static_cast<NativeCallsProvider*>(self)->dispatch(NativeCallsClient::Call::fromC(*call));
        });
        // clang-format on
    }

    static HaylenResult cancelEntry(void* self, uint64_t id, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NativeCallsClient::kName, "cancel", {}}, [&] { static_cast<NativeCallsProvider*>(self)->cancel(id); });
    }

    static HaylenResult reportErrorEntry(void* self, HaylenString report, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NativeCallsClient::kName, "reportError", {}}, [&] { static_cast<NativeCallsProvider*>(self)->reportError(haylen::core::ContractValues::fromC(report)); });
    }

    static HaylenResult deliverEntry(void* self, HaylenString event, HaylenString payload, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NativeCallsClient::kName, "deliver", {}}, [&] { static_cast<NativeCallsProvider*>(self)->deliver(haylen::core::ContractValues::fromC(event), haylen::core::ContractValues::fromC(payload)); });
    }

    [[nodiscard]] static const HaylenPlatformNativeCallsTable& getTable() noexcept {
        static constexpr HaylenPlatformNativeCallsTable table{.getPlugins = &NativeCallsProvider::getPluginsEntry, .dispatch = &NativeCallsProvider::dispatchEntry, .cancel = &NativeCallsProvider::cancelEntry, .reportError = &NativeCallsProvider::reportErrorEntry, .deliver = &NativeCallsProvider::deliverEntry};
        return table;
    }
};

} // namespace haylen::platform
