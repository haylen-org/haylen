// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `1ca1542c250d1565c289e8dbc97ff38560fe953cb34568dc560cad5a904f3417`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/net/KeyPair.hpp"
#include "haylen/net/PeerClient.hpp"
#include "haylen/net/SessionClient.hpp"
#include "haylen/net/SocketsClient.hpp"

namespace haylen::net {

// The client of the service `haylen.net.Sessions`, which calls the table of its provider. The sessions of players of the engine, which plugins open as a server, a client or a member. The network plugin reads and writes them in every frame, and the tools of the network measure their peers as those of the app. A field of the options that is 0 or empty takes the value that its documentation names, and each function fails with `invalid` for options out of their ranges and with `unsupported` where the platform lacks what the session needs.
class SessionsClient final {
  public:
    // A session over UDP of native apps and dedicated servers.
    struct UdpOptions {
        static constexpr std::uint64_t kType = HAYLEN_NET_SESSIONS_UDP_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Sessions.UdpOptions";

        PeerClient::Role role{};
        std::string_view host{};
        std::uint32_t port{};
        std::uint64_t maxMessageSize{};
        std::uint32_t maxConnections{};
        double timeout{};
        double resumeWindow{};
        std::span<const std::byte> secretKey{};
        std::span<const std::byte> serverKey{};
        std::span<const std::byte> tokenKey{};
        std::string_view serverName{};
        std::span<const std::byte> token{};
        double maxHandshakesPerSecond{};
        double maxPacketsPerSecond{};
        bool ignoresStun{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetSessionsUdpOptions toC(const UdpOptions& value) noexcept {
            HaylenNetSessionsUdpOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.role = static_cast<std::uint32_t>(value.role);
            result.host = haylen::core::ContractValues::toC(value.host);
            result.port = value.port;
            result.maxMessageSize = value.maxMessageSize;
            result.maxConnections = value.maxConnections;
            result.timeout = value.timeout;
            result.resumeWindow = value.resumeWindow;
            result.secretKey = haylen::core::ContractValues::toC(value.secretKey);
            result.serverKey = haylen::core::ContractValues::toC(value.serverKey);
            result.tokenKey = haylen::core::ContractValues::toC(value.tokenKey);
            result.serverName = haylen::core::ContractValues::toC(value.serverName);
            result.token = haylen::core::ContractValues::toC(value.token);
            result.maxHandshakesPerSecond = value.maxHandshakesPerSecond;
            result.maxPacketsPerSecond = value.maxPacketsPerSecond;
            result.ignoresStun = value.ignoresStun;
            return result;
        }
        [[nodiscard]] static UdpOptions fromC(const HaylenNetSessionsUdpOptions& value) noexcept {
            UdpOptions result;
            result.role = static_cast<PeerClient::Role>(value.role);
            result.host = haylen::core::ContractValues::fromC(value.host);
            result.port = value.port;
            result.maxMessageSize = value.maxMessageSize;
            result.maxConnections = value.maxConnections;
            result.timeout = value.timeout;
            result.resumeWindow = value.resumeWindow;
            result.secretKey = haylen::core::ContractValues::fromC(value.secretKey);
            result.serverKey = haylen::core::ContractValues::fromC(value.serverKey);
            result.tokenKey = haylen::core::ContractValues::fromC(value.tokenKey);
            result.serverName = haylen::core::ContractValues::fromC(value.serverName);
            result.token = haylen::core::ContractValues::fromC(value.token);
            result.maxHandshakesPerSecond = value.maxHandshakesPerSecond;
            result.maxPacketsPerSecond = value.maxPacketsPerSecond;
            result.ignoresStun = value.ignoresStun;
            result.next = value.header.next;
            return result;
        }
    };

    // A session over WebSockets, whose clients run on every platform.
    struct WebSocketOptions {
        static constexpr std::uint64_t kType = HAYLEN_NET_SESSIONS_WEB_SOCKET_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Sessions.WebSocketOptions";

        PeerClient::Role role{};
        std::string_view url{};
        float connectTimeout{};
        std::string_view host{};
        std::uint32_t port{};
        std::uint64_t maxMessageSize{};
        std::uint32_t maxConnections{};
        std::string_view certificateFile{};
        std::string_view keyFile{};
        float keepAlive{};
        double resumeWindow{};
        SocketsClient::Reconnect reconnect{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetSessionsWebSocketOptions toC(const WebSocketOptions& value) noexcept {
            HaylenNetSessionsWebSocketOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.role = static_cast<std::uint32_t>(value.role);
            result.url = haylen::core::ContractValues::toC(value.url);
            result.connectTimeout = value.connectTimeout;
            result.host = haylen::core::ContractValues::toC(value.host);
            result.port = value.port;
            result.maxMessageSize = value.maxMessageSize;
            result.maxConnections = value.maxConnections;
            result.certificateFile = haylen::core::ContractValues::toC(value.certificateFile);
            result.keyFile = haylen::core::ContractValues::toC(value.keyFile);
            result.keepAlive = value.keepAlive;
            result.resumeWindow = value.resumeWindow;
            result.reconnect = SocketsClient::Reconnect::toC(value.reconnect);
            return result;
        }
        [[nodiscard]] static WebSocketOptions fromC(const HaylenNetSessionsWebSocketOptions& value) noexcept {
            WebSocketOptions result;
            result.role = static_cast<PeerClient::Role>(value.role);
            result.url = haylen::core::ContractValues::fromC(value.url);
            result.connectTimeout = value.connectTimeout;
            result.host = haylen::core::ContractValues::fromC(value.host);
            result.port = value.port;
            result.maxMessageSize = value.maxMessageSize;
            result.maxConnections = value.maxConnections;
            result.certificateFile = haylen::core::ContractValues::fromC(value.certificateFile);
            result.keyFile = haylen::core::ContractValues::fromC(value.keyFile);
            result.keepAlive = value.keepAlive;
            result.resumeWindow = value.resumeWindow;
            result.reconnect = SocketsClient::Reconnect::fromC(value.reconnect);
            result.next = value.header.next;
            return result;
        }
    };

    // A STUN or TURN server, which finds the way between the networks of two players or carries their bytes where no direct way exists.
    struct IceServer {
        static constexpr std::uint64_t kType = HAYLEN_NET_SESSIONS_ICE_SERVER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Sessions.IceServer";

        std::span<const HaylenString> urls{};
        std::string_view username{};
        std::string_view credential{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetSessionsIceServer toC(const IceServer& value) noexcept {
            HaylenNetSessionsIceServer result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.urls = value.urls.data();
            result.urlsCount = value.urls.size();
            result.username = haylen::core::ContractValues::toC(value.username);
            result.credential = haylen::core::ContractValues::toC(value.credential);
            return result;
        }
        [[nodiscard]] static IceServer fromC(const HaylenNetSessionsIceServer& value) noexcept {
            IceServer result;
            result.urls = value.urlsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.urls, value.urlsCount);
            result.username = haylen::core::ContractValues::fromC(value.username);
            result.credential = haylen::core::ContractValues::fromC(value.credential);
            result.next = value.header.next;
            return result;
        }
    };

    // A session over the data channels of WebRTC, whose players reach each other directly, on a page of a browser too, once the caller carries their signals.
    struct WebRtcOptions {
        static constexpr std::uint64_t kType = HAYLEN_NET_SESSIONS_WEB_RTC_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Sessions.WebRtcOptions";

        PeerClient::Role role{};
        std::uint32_t player{};
        std::span<const HaylenNetSessionsIceServer> iceServers{};
        bool localAddresses{};
        double signalTimeout{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetSessionsWebRtcOptions toC(const WebRtcOptions& value) noexcept {
            HaylenNetSessionsWebRtcOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.role = static_cast<std::uint32_t>(value.role);
            result.player = value.player;
            result.iceServers = value.iceServers.data();
            result.iceServersCount = value.iceServers.size();
            result.localAddresses = value.localAddresses;
            result.signalTimeout = value.signalTimeout;
            return result;
        }
        [[nodiscard]] static WebRtcOptions fromC(const HaylenNetSessionsWebRtcOptions& value) noexcept {
            WebRtcOptions result;
            result.role = static_cast<PeerClient::Role>(value.role);
            result.player = value.player;
            result.iceServers = value.iceServersCount == 0 ? std::span<const HaylenNetSessionsIceServer>() : std::span<const HaylenNetSessionsIceServer>(value.iceServers, value.iceServersCount);
            result.localAddresses = value.localAddresses;
            result.signalTimeout = value.signalTimeout;
            result.next = value.header.next;
            return result;
        }
    };

    // A session over UDP whose players reach each other directly once the caller carries their signals, on every platform but a page of a browser.
    struct DirectOptions {
        static constexpr std::uint64_t kType = HAYLEN_NET_SESSIONS_DIRECT_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Sessions.DirectOptions";

        PeerClient::Role role{};
        std::uint32_t player{};
        std::span<const HaylenNetSessionsIceServer> iceServers{};
        bool localAddresses{};
        std::uint64_t maxMessageSize{};
        double timeout{};
        double signalTimeout{};
        double maxPacketsPerSecond{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetSessionsDirectOptions toC(const DirectOptions& value) noexcept {
            HaylenNetSessionsDirectOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.role = static_cast<std::uint32_t>(value.role);
            result.player = value.player;
            result.iceServers = value.iceServers.data();
            result.iceServersCount = value.iceServers.size();
            result.localAddresses = value.localAddresses;
            result.maxMessageSize = value.maxMessageSize;
            result.timeout = value.timeout;
            result.signalTimeout = value.signalTimeout;
            result.maxPacketsPerSecond = value.maxPacketsPerSecond;
            return result;
        }
        [[nodiscard]] static DirectOptions fromC(const HaylenNetSessionsDirectOptions& value) noexcept {
            DirectOptions result;
            result.role = static_cast<PeerClient::Role>(value.role);
            result.player = value.player;
            result.iceServers = value.iceServersCount == 0 ? std::span<const HaylenNetSessionsIceServer>() : std::span<const HaylenNetSessionsIceServer>(value.iceServers, value.iceServersCount);
            result.localAddresses = value.localAddresses;
            result.maxMessageSize = value.maxMessageSize;
            result.timeout = value.timeout;
            result.signalTimeout = value.signalTimeout;
            result.maxPacketsPerSecond = value.maxPacketsPerSecond;
            result.next = value.header.next;
            return result;
        }
    };

    // A session over WebTransport, whose clients also run on a page of a browser with messages that may be lost.
    struct WebTransportOptions {
        static constexpr std::uint64_t kType = HAYLEN_NET_SESSIONS_WEB_TRANSPORT_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Sessions.WebTransportOptions";

        PeerClient::Role role{};
        std::string_view url{};
        std::span<const HaylenString> serverCertificateHashes{};
        std::string_view fallbackUrl{};
        std::string_view host{};
        std::uint32_t port{};
        std::uint64_t maxMessageSize{};
        std::uint32_t maxConnections{};
        std::string_view certificateFile{};
        std::string_view keyFile{};
        bool developmentCertificate{};
        float keepAlive{};
        double resumeWindow{};
        SocketsClient::Reconnect reconnect{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetSessionsWebTransportOptions toC(const WebTransportOptions& value) noexcept {
            HaylenNetSessionsWebTransportOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.role = static_cast<std::uint32_t>(value.role);
            result.url = haylen::core::ContractValues::toC(value.url);
            result.serverCertificateHashes = value.serverCertificateHashes.data();
            result.serverCertificateHashesCount = value.serverCertificateHashes.size();
            result.fallbackUrl = haylen::core::ContractValues::toC(value.fallbackUrl);
            result.host = haylen::core::ContractValues::toC(value.host);
            result.port = value.port;
            result.maxMessageSize = value.maxMessageSize;
            result.maxConnections = value.maxConnections;
            result.certificateFile = haylen::core::ContractValues::toC(value.certificateFile);
            result.keyFile = haylen::core::ContractValues::toC(value.keyFile);
            result.developmentCertificate = value.developmentCertificate;
            result.keepAlive = value.keepAlive;
            result.resumeWindow = value.resumeWindow;
            result.reconnect = SocketsClient::Reconnect::toC(value.reconnect);
            return result;
        }
        [[nodiscard]] static WebTransportOptions fromC(const HaylenNetSessionsWebTransportOptions& value) noexcept {
            WebTransportOptions result;
            result.role = static_cast<PeerClient::Role>(value.role);
            result.url = haylen::core::ContractValues::fromC(value.url);
            result.serverCertificateHashes = value.serverCertificateHashesCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.serverCertificateHashes, value.serverCertificateHashesCount);
            result.fallbackUrl = haylen::core::ContractValues::fromC(value.fallbackUrl);
            result.host = haylen::core::ContractValues::fromC(value.host);
            result.port = value.port;
            result.maxMessageSize = value.maxMessageSize;
            result.maxConnections = value.maxConnections;
            result.certificateFile = haylen::core::ContractValues::fromC(value.certificateFile);
            result.keyFile = haylen::core::ContractValues::fromC(value.keyFile);
            result.developmentCertificate = value.developmentCertificate;
            result.keepAlive = value.keepAlive;
            result.resumeWindow = value.resumeWindow;
            result.reconnect = SocketsClient::Reconnect::fromC(value.reconnect);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.net.Sessions";

    SessionsClient() = default;
    explicit SessionsClient(HaylenObject object) noexcept : table(static_cast<const HaylenNetSessionsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] KeyPair makeKeyPair() const {
        HaylenNetKeyPair result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->makeKeyPair(self, &result, failure.getError());
        failure.check(code, kName, "makeKeyPair");
        return KeyPair::fromC(result);
    }

    [[nodiscard]] SessionClient openUdp(const SessionsClient::UdpOptions& options) const {
        const HaylenNetSessionsUdpOptions optionsValue = SessionsClient::UdpOptions::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->openUdp(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "openUdp");
        failure.requireWhole<SessionClient>(result, kName, "openUdp");
        return SessionClient(result);
    }

    [[nodiscard]] SessionClient openWebSocket(const SessionsClient::WebSocketOptions& options) const {
        const HaylenNetSessionsWebSocketOptions optionsValue = SessionsClient::WebSocketOptions::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->openWebSocket(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "openWebSocket");
        failure.requireWhole<SessionClient>(result, kName, "openWebSocket");
        return SessionClient(result);
    }

    [[nodiscard]] SessionClient openWebRtc(const SessionsClient::WebRtcOptions& options) const {
        const HaylenNetSessionsWebRtcOptions optionsValue = SessionsClient::WebRtcOptions::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->openWebRtc(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "openWebRtc");
        failure.requireWhole<SessionClient>(result, kName, "openWebRtc");
        return SessionClient(result);
    }

    [[nodiscard]] SessionClient openDirect(const SessionsClient::DirectOptions& options) const {
        const HaylenNetSessionsDirectOptions optionsValue = SessionsClient::DirectOptions::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->openDirect(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "openDirect");
        failure.requireWhole<SessionClient>(result, kName, "openDirect");
        return SessionClient(result);
    }

    [[nodiscard]] SessionClient openWebTransport(const SessionsClient::WebTransportOptions& options) const {
        const HaylenNetSessionsWebTransportOptions optionsValue = SessionsClient::WebTransportOptions::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->openWebTransport(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "openWebTransport");
        failure.requireWhole<SessionClient>(result, kName, "openWebTransport");
        return SessionClient(result);
    }

  private:
    const HaylenNetSessionsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::net
