// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `4d118cab747fc85510da711ae9a46ca0038ca6b128ce08ec946f17cfb1f09e7b`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/net/WebSocketClient.hpp"

namespace haylen::net {

// The base of an implementation of `haylen.net.WebSocket`, whose object fills the table of the contract with the functions of the class.
class WebSocketProvider {
  public:
    virtual ~WebSocketProvider() = default;

    WebSocketProvider(const WebSocketProvider&) = delete;
    WebSocketProvider& operator=(const WebSocketProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] WebSocketClient getClient() noexcept {
        return WebSocketClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static WebSocketProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<WebSocketProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual WebSocketClient::State getState() noexcept = 0;
    virtual void send(std::span<const std::byte> data, WebSocketClient::MessageKind kind) = 0;
    virtual void ping(std::span<const std::byte> payload) = 0;
    [[nodiscard]] virtual double getRoundTrip() noexcept = 0;
    [[nodiscard]] virtual std::uint64_t getBufferedAmount() noexcept = 0;
    virtual void close(std::int32_t closeCode, std::string_view reason) = 0;
    virtual void release() noexcept = 0;

  protected:
    WebSocketProvider() = default;

  private:
    static uint32_t getStateEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WebSocketClient::kName, "getState", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<WebSocketProvider*>(self)->getState()); });
    }

    static HaylenResult sendEntry(void* self, HaylenBytes data, uint32_t kind, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WebSocketClient::kName, "send", {}}, [&] { static_cast<WebSocketProvider*>(self)->send(haylen::core::ContractValues::fromC(data), static_cast<WebSocketClient::MessageKind>(kind)); });
    }

    static HaylenResult pingEntry(void* self, HaylenBytes payload, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WebSocketClient::kName, "ping", {}}, [&] { static_cast<WebSocketProvider*>(self)->ping(haylen::core::ContractValues::fromC(payload)); });
    }

    static double getRoundTripEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WebSocketClient::kName, "getRoundTrip", {}}, [&]() noexcept { return static_cast<WebSocketProvider*>(self)->getRoundTrip(); });
    }

    static uint64_t getBufferedAmountEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WebSocketClient::kName, "getBufferedAmount", {}}, [&]() noexcept { return static_cast<WebSocketProvider*>(self)->getBufferedAmount(); });
    }

    static HaylenResult closeEntry(void* self, int32_t closeCode, HaylenString reason, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WebSocketClient::kName, "close", {}}, [&] { static_cast<WebSocketProvider*>(self)->close(closeCode, haylen::core::ContractValues::fromC(reason)); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WebSocketClient::kName, "release", {}}, [&]() noexcept { static_cast<WebSocketProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenNetWebSocketTable& getTable() noexcept {
        static constexpr HaylenNetWebSocketTable table{.getState = &WebSocketProvider::getStateEntry, .send = &WebSocketProvider::sendEntry, .ping = &WebSocketProvider::pingEntry, .getRoundTrip = &WebSocketProvider::getRoundTripEntry, .getBufferedAmount = &WebSocketProvider::getBufferedAmountEntry, .close = &WebSocketProvider::closeEntry, .release = &WebSocketProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::net
