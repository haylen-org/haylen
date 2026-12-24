// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `44bc3149f07c30ef31d6c0cc02b3993ea85e2fa6eb52417d3ee9ba425eae30db`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/BridgeHandlerClient.hpp"
#include "haylen/platform/NativeCallsClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.BridgeHandler`, whose object fills the table of the contract with the functions of the class.
class BridgeHandlerProvider {
  public:
    virtual ~BridgeHandlerProvider() = default;

    BridgeHandlerProvider(const BridgeHandlerProvider&) = delete;
    BridgeHandlerProvider& operator=(const BridgeHandlerProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] BridgeHandlerClient getClient() noexcept {
        return BridgeHandlerClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static BridgeHandlerProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<BridgeHandlerProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void call(const NativeCallsClient::Call& call) = 0;
    virtual void cancel(std::uint64_t id) noexcept = 0;

  protected:
    BridgeHandlerProvider() = default;

  private:
    static HaylenResult callEntry(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BridgeHandlerClient::kName, "call", {{call == nullptr ? nullptr : &call->header, HAYLEN_PLATFORM_NATIVE_CALLS_CALL_TYPE, "haylen.platform.NativeCalls.Call"}}}, [&] {
            haylen::core::ContractChain::requireKnown(call->header.next, static_cast<BridgeHandlerProvider*>(self)->getKnownChains(), BridgeHandlerClient::kName, "call");
            static_cast<BridgeHandlerProvider*>(self)->call(NativeCallsClient::Call::fromC(*call));
        });
        // clang-format on
    }

    static void cancelEntry(void* self, uint64_t id) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, BridgeHandlerClient::kName, "cancel", {}}, [&]() noexcept { static_cast<BridgeHandlerProvider*>(self)->cancel(id); });
    }

    [[nodiscard]] static const HaylenPlatformBridgeHandlerTable& getTable() noexcept {
        static constexpr HaylenPlatformBridgeHandlerTable table{.call = &BridgeHandlerProvider::callEntry, .cancel = &BridgeHandlerProvider::cancelEntry};
        return table;
    }
};

} // namespace haylen::platform
