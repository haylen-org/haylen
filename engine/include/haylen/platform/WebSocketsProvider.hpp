// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `3c336af312bbd985b975fcc4b1fa42ef8f914efa309c5a0e49b78a692a967bb0`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/WebSocketConnectionClient.hpp"
#include "haylen/platform/WebSocketsClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.WebSockets`, whose object fills the table of the contract with the functions of the class.
class WebSocketsProvider {
  public:
    virtual ~WebSocketsProvider() = default;

    WebSocketsProvider(const WebSocketsProvider&) = delete;
    WebSocketsProvider& operator=(const WebSocketsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] WebSocketsClient getClient() noexcept {
        return WebSocketsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static WebSocketsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<WebSocketsProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual WebSocketConnectionClient open(std::string_view url, std::span<const HaylenString> protocols, HaylenCallback events) = 0;

  protected:
    WebSocketsProvider() = default;

  private:
    static HaylenResult openEntry(void* self, HaylenString url, const HaylenString* protocols, size_t protocolsCount, HaylenCallback events, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WebSocketsClient::kName, "open", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(events);
        }, [&](auto& handed) {
            handed.pass();
            *result = static_cast<WebSocketsProvider*>(self)->open(haylen::core::ContractValues::fromC(url), protocolsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(protocols, protocolsCount), events).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenPlatformWebSocketsTable& getTable() noexcept {
        static constexpr HaylenPlatformWebSocketsTable table{.open = &WebSocketsProvider::openEntry};
        return table;
    }
};

} // namespace haylen::platform
