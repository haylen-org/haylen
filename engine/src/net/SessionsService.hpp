#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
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

    [[nodiscard]] SessionClient openUdp(const SessionsClient::UdpOptions& options) override;
    [[nodiscard]] SessionClient openWebSocket(const SessionsClient::WebSocketOptions& options) override;
    [[nodiscard]] SessionClient openWebRtc(const SessionsClient::WebRtcOptions& options) override;
    [[nodiscard]] SessionClient openDirect(const SessionsClient::DirectOptions& options) override;
    [[nodiscard]] SessionClient openWebTransport(const SessionsClient::WebTransportOptions& options) override;

  private:
    // What every session of the contract shares: the peer that the watch of the plugin follows and the answers of a session without a port, a certificate, tokens or signals.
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

    static constexpr std::size_t kKeySize = 32;
    static constexpr std::uint32_t kMaxPort = 65535;

    // Runs the call and turns what the classes of the engine throw for options out of their ranges into the result of the contract.
    template <std::invocable Call> static auto checked(Call&& call);

    // Sets the option unless the value is the 0 that stands for the default of the engine.
    template <typename Option, typename Value> static void set(Option& option, Value value);

    static void write(HaylenSink events, const SessionClient::Event& event) noexcept;

    // Writes an event of a session of the engine, whose kind has the same name in the contract.
    template <typename Event> static void forward(HaylenSink events, const Event& event) noexcept;
    static void checkRole(PeerClient::Role role, bool members);
    [[nodiscard]] static int readPort(std::uint32_t port);
    [[nodiscard]] static std::optional<UdpSession::Key> readKey(std::span<const std::byte> bytes, std::string_view name);
    [[nodiscard]] static std::vector<std::string> readTexts(std::span<const HaylenString> texts);

    [[nodiscard]] SessionClient hold(std::unique_ptr<Held> session);
    void release(const Held& session) noexcept;

    NetPlugin& plugin;
    std::vector<std::unique_ptr<Held>> sessions;
};

} // namespace haylen::net
