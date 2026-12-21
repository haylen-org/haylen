// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `5bec4fba773c8e377c878eee6f3965dbc48834c065fa353fe9b6838edf4fcecb`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/WebSocketConnectionClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.WebSocketConnection`, whose object fills the table of the contract with the functions of the class.
class WebSocketConnectionProvider {
  public:
    virtual ~WebSocketConnectionProvider() = default;

    WebSocketConnectionProvider(const WebSocketConnectionProvider&) = delete;
    WebSocketConnectionProvider& operator=(const WebSocketConnectionProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] WebSocketConnectionClient getClient() noexcept {
        return WebSocketConnectionClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static WebSocketConnectionProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<WebSocketConnectionProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void send(std::span<const std::byte> data, WebSocketConnectionClient::MessageKind kind) = 0;
    virtual void close(std::int32_t code, std::string_view reason) noexcept = 0;
    [[nodiscard]] virtual std::uint64_t getBufferedAmount() noexcept = 0;
    virtual void release() noexcept = 0;

  protected:
    WebSocketConnectionProvider() = default;

  private:
    static HaylenResult sendEntry(void* self, HaylenBytes data, uint32_t kind, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WebSocketConnectionClient::kName, "send", {}}, [&] { static_cast<WebSocketConnectionProvider*>(self)->send(haylen::core::ContractValues::fromC(data), static_cast<WebSocketConnectionClient::MessageKind>(kind)); });
    }

    static void closeEntry(void* self, int32_t code, HaylenString reason) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WebSocketConnectionClient::kName, "close", {}}, [&]() noexcept { static_cast<WebSocketConnectionProvider*>(self)->close(code, haylen::core::ContractValues::fromC(reason)); });
    }

    static uint64_t getBufferedAmountEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WebSocketConnectionClient::kName, "getBufferedAmount", {}}, [&]() noexcept { return static_cast<WebSocketConnectionProvider*>(self)->getBufferedAmount(); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WebSocketConnectionClient::kName, "release", {}}, [&]() noexcept { static_cast<WebSocketConnectionProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenPlatformWebSocketConnectionTable& getTable() noexcept {
        static constexpr HaylenPlatformWebSocketConnectionTable table{.send = &WebSocketConnectionProvider::sendEntry, .close = &WebSocketConnectionProvider::closeEntry, .getBufferedAmount = &WebSocketConnectionProvider::getBufferedAmountEntry, .release = &WebSocketConnectionProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::platform
