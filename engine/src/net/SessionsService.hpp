#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/net/KeyPair.hpp"
#include "haylen/net/Peer.hpp"
#include "haylen/net/PeerClient.hpp"
#include "haylen/net/SessionClient.hpp"
#include "haylen/net/SessionProvider.hpp"
#include "haylen/net/SessionsClient.hpp"
#include "haylen/net/SessionsProvider.hpp"
#include "haylen/net/UdpSession.hpp"

namespace haylen::net {

class NetPlugin;

// The service `haylen.net.Sessions`, which opens the sessions of the engine for plugins of every language through the network plugin, as an app opens its own.
class SessionsService final : public SessionsProvider {
  public:
    explicit SessionsService(NetPlugin& owner) noexcept;
    ~SessionsService() override;

    // Lets go of the sessions that a plugin never released, which the stop of the network plugin needs.
    void stop() noexcept;

    [[nodiscard]] KeyPair makeKeyPair() override;
    [[nodiscard]] SessionClient openUdp(const SessionsClient::UdpOptions& options) override;
    [[nodiscard]] SessionClient openWebSocket(const SessionsClient::WebSocketOptions& options) override;
    [[nodiscard]] SessionClient openWebRtc(const SessionsClient::WebRtcOptions& options) override;
    [[nodiscard]] SessionClient openDirect(const SessionsClient::DirectOptions& options) override;
    [[nodiscard]] SessionClient openWebTransport(const SessionsClient::WebTransportOptions& options) override;

  private:
    // What every session of the contract shares: the peer that the watch of the plugin follows and the answers of a session without a port, a certificate, tokens or signals. A plugin may release a session as it reads its events, such as one that failed, so each `receive` holds what it reads.
    class Held : public SessionProvider {
      public:
        explicit Held(SessionsService& owner) noexcept : service(owner) {}

        [[nodiscard]] PeerClient addPeer() final;
        [[nodiscard]] std::uint32_t getPort() noexcept override;
        [[nodiscard]] std::string_view getCertificateHash() noexcept override;
        [[nodiscard]] std::span<const std::byte> getTokenData(std::uint32_t player) override;
        void connect(std::uint32_t player) override;
        void signal(std::uint32_t player, std::string_view text) override;
        void receive(HaylenSink events) noexcept override;
        void release() noexcept final;

      protected:
        [[nodiscard]] virtual Peer open() = 0;

        SessionsService& service;
    };

    class Udp;
    class WebSocketClient;
    class WebSocketHost;
    class Signalled;
    class WebTransportClient;
    class WebTransportHost;

    static void write(HaylenSink events, const SessionClient::Event& event) noexcept;

    // Writes an event of a session of the engine, whose kind has the same name in the contract.
    template <typename Event> static void forward(HaylenSink events, const Event& event) noexcept;
    static void checkRole(PeerClient::Role role, bool members);

    // Returns none for an empty key, which leaves the option out.
    [[nodiscard]] static std::optional<UdpSession::Key> readKey(std::span<const std::byte> bytes, std::string_view name);

    [[nodiscard]] SessionClient hold(std::unique_ptr<Held> session);
    void release(const Held& session) noexcept;

    NetPlugin& plugin;
    std::vector<std::unique_ptr<Held>> sessions;

    // The keys that `makeKeyPair` answered last.
    UdpSession::KeyPair keys;
};

} // namespace haylen::net
