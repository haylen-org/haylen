// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `8b4778a53e0816e877486b7e7902607f106e70df1aa476b0b77583b1bc66c575`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/net/KeyPair.hpp"
#include "haylen/net/SessionClient.hpp"
#include "haylen/net/SessionsClient.hpp"

namespace haylen::net {

// The base of an implementation of `haylen.net.Sessions`, whose object fills the table of the contract with the functions of the class.
class SessionsProvider {
  public:
    virtual ~SessionsProvider() = default;

    SessionsProvider(const SessionsProvider&) = delete;
    SessionsProvider& operator=(const SessionsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SessionsClient getClient() noexcept {
        return SessionsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SessionsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SessionsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] SessionsClient getInner() const noexcept {
        return SessionsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual KeyPair makeKeyPair() = 0;
    [[nodiscard]] virtual SessionClient openUdp(const SessionsClient::UdpOptions& options) = 0;
    [[nodiscard]] virtual SessionClient openWebSocket(const SessionsClient::WebSocketOptions& options) = 0;
    [[nodiscard]] virtual SessionClient openWebRtc(const SessionsClient::WebRtcOptions& options) = 0;
    [[nodiscard]] virtual SessionClient openDirect(const SessionsClient::DirectOptions& options) = 0;
    [[nodiscard]] virtual SessionClient openWebTransport(const SessionsClient::WebTransportOptions& options) = 0;

  protected:
    SessionsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult makeKeyPairEntry(void* self, HaylenNetKeyPair* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "makeKeyPair", {}}, [&] { *result = KeyPair::toC(static_cast<SessionsProvider*>(self)->makeKeyPair()); });
    }

    static HaylenResult openUdpEntry(void* self, const HaylenNetSessionsUdpOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "openUdp", {{options == nullptr ? nullptr : &options->header, HAYLEN_NET_SESSIONS_UDP_OPTIONS_TYPE, "haylen.net.Sessions.UdpOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<SessionsProvider*>(self)->getKnownChains(), SessionsClient::kName, "openUdp");
            *result = static_cast<SessionsProvider*>(self)->openUdp(SessionsClient::UdpOptions::fromC(*options)).getObject();
        });
        // clang-format on
    }

    static HaylenResult openWebSocketEntry(void* self, const HaylenNetSessionsWebSocketOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "openWebSocket", {{options == nullptr ? nullptr : &options->header, HAYLEN_NET_SESSIONS_WEB_SOCKET_OPTIONS_TYPE, "haylen.net.Sessions.WebSocketOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<SessionsProvider*>(self)->getKnownChains(), SessionsClient::kName, "openWebSocket");
            *result = static_cast<SessionsProvider*>(self)->openWebSocket(SessionsClient::WebSocketOptions::fromC(*options)).getObject();
        });
        // clang-format on
    }

    static HaylenResult openWebRtcEntry(void* self, const HaylenNetSessionsWebRtcOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "openWebRtc", {{options == nullptr ? nullptr : &options->header, HAYLEN_NET_SESSIONS_WEB_RTC_OPTIONS_TYPE, "haylen.net.Sessions.WebRtcOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<SessionsProvider*>(self)->getKnownChains(), SessionsClient::kName, "openWebRtc");
            *result = static_cast<SessionsProvider*>(self)->openWebRtc(SessionsClient::WebRtcOptions::fromC(*options)).getObject();
        });
        // clang-format on
    }

    static HaylenResult openDirectEntry(void* self, const HaylenNetSessionsDirectOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "openDirect", {{options == nullptr ? nullptr : &options->header, HAYLEN_NET_SESSIONS_DIRECT_OPTIONS_TYPE, "haylen.net.Sessions.DirectOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<SessionsProvider*>(self)->getKnownChains(), SessionsClient::kName, "openDirect");
            *result = static_cast<SessionsProvider*>(self)->openDirect(SessionsClient::DirectOptions::fromC(*options)).getObject();
        });
        // clang-format on
    }

    static HaylenResult openWebTransportEntry(void* self, const HaylenNetSessionsWebTransportOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "openWebTransport", {{options == nullptr ? nullptr : &options->header, HAYLEN_NET_SESSIONS_WEB_TRANSPORT_OPTIONS_TYPE, "haylen.net.Sessions.WebTransportOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<SessionsProvider*>(self)->getKnownChains(), SessionsClient::kName, "openWebTransport");
            *result = static_cast<SessionsProvider*>(self)->openWebTransport(SessionsClient::WebTransportOptions::fromC(*options)).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenNetSessionsTable& getTable() noexcept {
        static constexpr HaylenNetSessionsTable table{.makeKeyPair = &SessionsProvider::makeKeyPairEntry, .openUdp = &SessionsProvider::openUdpEntry, .openWebSocket = &SessionsProvider::openWebSocketEntry, .openWebRtc = &SessionsProvider::openWebRtcEntry, .openDirect = &SessionsProvider::openDirectEntry, .openWebTransport = &SessionsProvider::openWebTransportEntry};
        return table;
    }
};

} // namespace haylen::net
