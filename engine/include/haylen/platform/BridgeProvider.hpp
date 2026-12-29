// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `4924f0df47d3496359549f65b17c014eefe48c288b83af1db43581f728bc0931`.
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

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] BridgeClient getInner() const noexcept {
        return BridgeClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    [[nodiscard]] virtual HaylenHandle call(const BridgeClient::Call& call, HaylenCallback answer) = 0;
    [[nodiscard]] virtual HaylenHandle openScreen(const BridgeClient::Screen& screen, HaylenCallback answer) = 0;
    virtual void cancel(HaylenHandle call) = 0;
    virtual HaylenHandle listen(std::string_view event, HaylenCallback listener, HaylenOwner owner) = 0;
    virtual void removeListener(HaylenHandle listener) = 0;

  protected:
    BridgeProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult callEntry(void* self, const HaylenPlatformBridgeCall* call, HaylenCallback answer, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BridgeClient::kName, "call", {{call == nullptr ? nullptr : &call->header, HAYLEN_PLATFORM_BRIDGE_CALL_TYPE, "haylen.platform.Bridge.Call"}}}, [&]() noexcept {
            if (call != nullptr && call->header.type == HAYLEN_PLATFORM_BRIDGE_CALL_TYPE) {
                static_cast<BridgeProvider*>(self)->releaseChain(call->header.next);
            }
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(call->header.next, static_cast<BridgeProvider*>(self)->getKnownChains(), BridgeClient::kName, "call");
            const auto callValue = BridgeClient::Call::fromC(*call);
            handed.pass();
            *result = static_cast<BridgeProvider*>(self)->call(callValue, answer);
        });
        // clang-format on
    }

    static HaylenResult openScreenEntry(void* self, const HaylenPlatformBridgeScreen* screen, HaylenCallback answer, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BridgeClient::kName, "openScreen", {{screen == nullptr ? nullptr : &screen->header, HAYLEN_PLATFORM_BRIDGE_SCREEN_TYPE, "haylen.platform.Bridge.Screen"}}}, [&]() noexcept {
            if (screen != nullptr && screen->header.type == HAYLEN_PLATFORM_BRIDGE_SCREEN_TYPE) {
                static_cast<BridgeProvider*>(self)->releaseChain(screen->header.next);
            }
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(screen->header.next, static_cast<BridgeProvider*>(self)->getKnownChains(), BridgeClient::kName, "openScreen");
            const auto screenValue = BridgeClient::Screen::fromC(*screen);
            handed.pass();
            *result = static_cast<BridgeProvider*>(self)->openScreen(screenValue, answer);
        });
        // clang-format on
    }

    static HaylenResult cancelEntry(void* self, HaylenHandle call, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BridgeClient::kName, "cancel", {}}, [&] { static_cast<BridgeProvider*>(self)->cancel(call); });
    }

    static HaylenResult listenEntry(void* self, HaylenString event, HaylenCallback listener, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BridgeClient::kName, "listen", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(listener);
        }, [&](auto& handed) {
            haylen::core::ContractArguments::requireOwner(owner, BridgeClient::kName, "listen", "owner");
            handed.pass();
            *result = static_cast<BridgeProvider*>(self)->listen(haylen::core::ContractValues::fromC(event), listener, owner);
        });
        // clang-format on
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
