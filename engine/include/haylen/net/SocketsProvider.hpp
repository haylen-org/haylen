// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `a8d0b56e451da8a7c0f65b5a982c793fb7798d398c2f5898adf7477f0dd0171d`.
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
#include "haylen/net/SocketClient.hpp"
#include "haylen/net/SocketsClient.hpp"
#include "haylen/net/UdpSocketClient.hpp"
#include "haylen/net/WebSocketClient.hpp"

namespace haylen::net {

// The base of an implementation of `haylen.net.Sockets`, whose object fills the table of the contract with the functions of the class.
class SocketsProvider {
  public:
    virtual ~SocketsProvider() = default;

    SocketsProvider(const SocketsProvider&) = delete;
    SocketsProvider& operator=(const SocketsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SocketsClient getClient() noexcept {
        return SocketsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SocketsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SocketsProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    [[nodiscard]] virtual WebSocketClient connectWebSocket(std::string_view url, const SocketsClient::WebSocketOptions& options, HaylenCallback events) = 0;
    [[nodiscard]] virtual SocketClient connectSocket(std::string_view host, std::uint32_t port, const SocketsClient::SocketOptions& options, HaylenCallback events) = 0;
    [[nodiscard]] virtual UdpSocketClient openUdpSocket(const SocketsClient::UdpSocketOptions& options, HaylenCallback events) = 0;
    [[nodiscard]] virtual std::uint64_t getOpenSocketCount() noexcept = 0;

  protected:
    SocketsProvider() = default;

  private:
    static HaylenResult connectWebSocketEntry(void* self, HaylenString url, const HaylenNetSocketsWebSocketOptions* options, HaylenCallback events, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SocketsClient::kName, "connectWebSocket", {{options == nullptr ? nullptr : &options->header, HAYLEN_NET_SOCKETS_WEB_SOCKET_OPTIONS_TYPE, "haylen.net.Sockets.WebSocketOptions"}}}, [&] {
            haylen::core::ContractArguments::check([&] {
                haylen::core::ContractChain::requireKnown(options->header.next, static_cast<SocketsProvider*>(self)->getKnownChains(), SocketsClient::kName, "connectWebSocket");
            }, [&]() noexcept {
                haylen::core::ContractArguments::release(events);
                static_cast<SocketsProvider*>(self)->releaseChain(options->header.next);
            });
            *result = static_cast<SocketsProvider*>(self)->connectWebSocket(haylen::core::ContractValues::fromC(url), SocketsClient::WebSocketOptions::fromC(*options), events).getObject();
        });
        // clang-format on
    }

    static HaylenResult connectSocketEntry(void* self, HaylenString host, uint32_t port, const HaylenNetSocketsSocketOptions* options, HaylenCallback events, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SocketsClient::kName, "connectSocket", {{options == nullptr ? nullptr : &options->header, HAYLEN_NET_SOCKETS_SOCKET_OPTIONS_TYPE, "haylen.net.Sockets.SocketOptions"}}}, [&] {
            haylen::core::ContractArguments::check([&] {
                haylen::core::ContractChain::requireKnown(options->header.next, static_cast<SocketsProvider*>(self)->getKnownChains(), SocketsClient::kName, "connectSocket");
            }, [&]() noexcept {
                haylen::core::ContractArguments::release(events);
                static_cast<SocketsProvider*>(self)->releaseChain(options->header.next);
            });
            *result = static_cast<SocketsProvider*>(self)->connectSocket(haylen::core::ContractValues::fromC(host), port, SocketsClient::SocketOptions::fromC(*options), events).getObject();
        });
        // clang-format on
    }

    static HaylenResult openUdpSocketEntry(void* self, const HaylenNetSocketsUdpSocketOptions* options, HaylenCallback events, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SocketsClient::kName, "openUdpSocket", {{options == nullptr ? nullptr : &options->header, HAYLEN_NET_SOCKETS_UDP_SOCKET_OPTIONS_TYPE, "haylen.net.Sockets.UdpSocketOptions"}}}, [&] {
            haylen::core::ContractArguments::check([&] {
                haylen::core::ContractChain::requireKnown(options->header.next, static_cast<SocketsProvider*>(self)->getKnownChains(), SocketsClient::kName, "openUdpSocket");
            }, [&]() noexcept {
                haylen::core::ContractArguments::release(events);
                static_cast<SocketsProvider*>(self)->releaseChain(options->header.next);
            });
            *result = static_cast<SocketsProvider*>(self)->openUdpSocket(SocketsClient::UdpSocketOptions::fromC(*options), events).getObject();
        });
        // clang-format on
    }

    static uint64_t getOpenSocketCountEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SocketsClient::kName, "getOpenSocketCount", {}}, [&]() noexcept { return static_cast<SocketsProvider*>(self)->getOpenSocketCount(); });
    }

    [[nodiscard]] static const HaylenNetSocketsTable& getTable() noexcept {
        static constexpr HaylenNetSocketsTable table{.connectWebSocket = &SocketsProvider::connectWebSocketEntry, .connectSocket = &SocketsProvider::connectSocketEntry, .openUdpSocket = &SocketsProvider::openUdpSocketEntry, .getOpenSocketCount = &SocketsProvider::getOpenSocketCountEntry};
        return table;
    }
};

} // namespace haylen::net
