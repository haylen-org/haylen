// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `997398edca9df0a2bab25384e9d9548563f63a6a4ffc17fff128228872b1cf79`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/BridgeClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.Bridge`, whose object fills the table of the contract with the functions of the class.
class BridgeProvider {
  public:
    virtual ~BridgeProvider() = default;

    BridgeProvider(const BridgeProvider&) = delete;
    BridgeProvider& operator=(const BridgeProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] BridgeClient getClient() noexcept {
        return BridgeClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static BridgeProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<BridgeProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle call(const BridgeClient::Call& call, HaylenCallback answer) = 0;
    [[nodiscard]] virtual HaylenHandle openScreen(const BridgeClient::Screen& screen, HaylenCallback answer) = 0;
    virtual void cancel(HaylenHandle call) = 0;
    [[nodiscard]] virtual HaylenHandle listen(std::string_view event, HaylenCallback listener, HaylenOwner owner) = 0;
    virtual void removeListener(HaylenHandle listener) = 0;

  protected:
    BridgeProvider() = default;

  private:
    static HaylenResult callEntry(void* self, const HaylenPlatformBridgeCall* call, HaylenCallback answer, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BridgeClient::kName, "call", {{call == nullptr ? nullptr : &call->header, HAYLEN_PLATFORM_BRIDGE_CALL_TYPE, "haylen.platform.Bridge.Call"}}}, [&] {
            haylen::core::ContractChain::requireKnown(call->header.next, static_cast<BridgeProvider*>(self)->getKnownChains(), BridgeClient::kName, "call");
            *result = static_cast<BridgeProvider*>(self)->call(BridgeClient::Call::fromC(*call), answer);
        });
        // clang-format on
    }

    static HaylenResult openScreenEntry(void* self, const HaylenPlatformBridgeScreen* screen, HaylenCallback answer, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BridgeClient::kName, "openScreen", {{screen == nullptr ? nullptr : &screen->header, HAYLEN_PLATFORM_BRIDGE_SCREEN_TYPE, "haylen.platform.Bridge.Screen"}}}, [&] {
            haylen::core::ContractChain::requireKnown(screen->header.next, static_cast<BridgeProvider*>(self)->getKnownChains(), BridgeClient::kName, "openScreen");
            *result = static_cast<BridgeProvider*>(self)->openScreen(BridgeClient::Screen::fromC(*screen), answer);
        });
        // clang-format on
    }

    static HaylenResult cancelEntry(void* self, HaylenHandle call, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BridgeClient::kName, "cancel", {}}, [&] { static_cast<BridgeProvider*>(self)->cancel(call); });
    }

    static HaylenResult listenEntry(void* self, HaylenString event, HaylenCallback listener, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BridgeClient::kName, "listen", {}}, [&] { *result = static_cast<BridgeProvider*>(self)->listen(haylen::core::ContractValues::fromC(event), listener, owner); });
    }

    static HaylenResult removeListenerEntry(void* self, HaylenHandle listener, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BridgeClient::kName, "removeListener", {}}, [&] { static_cast<BridgeProvider*>(self)->removeListener(listener); });
    }

    [[nodiscard]] static const HaylenPlatformBridgeTable& getTable() noexcept {
        static constexpr HaylenPlatformBridgeTable table{.call = &BridgeProvider::callEntry, .openScreen = &BridgeProvider::openScreenEntry, .cancel = &BridgeProvider::cancelEntry, .listen = &BridgeProvider::listenEntry, .removeListener = &BridgeProvider::removeListenerEntry};
        return table;
    }
};

} // namespace haylen::platform
