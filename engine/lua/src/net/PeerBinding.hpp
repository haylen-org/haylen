#pragma once

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/lua/Options.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/net/DirectSession.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/LocalNetwork.hpp"
#include "haylen/net/Peer.hpp"
#include "haylen/net/PeerWatch.hpp"
#include "haylen/net/SignalledSession.hpp"
#include "haylen/net/UdpSession.hpp"
#include "haylen/net/WebRtcSession.hpp"
#include "haylen/net/WebSocketServer.hpp"
#include "haylen/net/WebTransportServer.hpp"
#include "haylen/net/WebTransportSession.hpp"

namespace haylen::lua {

template <> struct Type<haylen::net::LocalNetwork> {
    static constexpr const char* kName = "haylen.LocalNetwork";
    using Storage = std::shared_ptr<haylen::net::LocalNetwork>;
};

template <> struct Type<haylen::net::WebRtcSession> {
    static constexpr const char* kName = "haylen.WebRtcSession";
    using Storage = std::shared_ptr<haylen::net::WebRtcSession>;
};

template <> struct Type<haylen::net::WebTransportSession> {
    static constexpr const char* kName = "haylen.WebTransportSession";
    using Storage = std::shared_ptr<haylen::net::WebTransportSession>;
};

template <> struct Type<haylen::net::WebSocketServer> {
    static constexpr const char* kName = "haylen.WebSocketServer";
    using Storage = std::shared_ptr<haylen::net::WebSocketServer>;
};

template <> struct Type<haylen::net::WebTransportServer> {
    static constexpr const char* kName = "haylen.WebTransportServer";
    using Storage = std::shared_ptr<haylen::net::WebTransportServer>;
};

template <> struct Type<haylen::net::DirectSession> {
    static constexpr const char* kName = "haylen.DirectSession";
    using Storage = std::shared_ptr<haylen::net::DirectSession>;

    [[nodiscard]] static haylen::net::DirectSession* resolve(const Storage& storage) noexcept {
        return storage.get();
    }
};

template <> struct Type<haylen::net::UdpSession> {
    static constexpr const char* kName = "haylen.UdpSession";
    using Storage = std::shared_ptr<haylen::net::UdpSession>;
};

template <> struct Type<haylen::net::Peer> {
    static constexpr const char* kName = "haylen.Peer";
    using Storage = haylen::net::Peer;
};

} // namespace haylen::lua

namespace haylen::lua::net {

// Installs the `Peer` class, which a script uses to talk with the other players of a session over a transport of the engine or of a plugin, the `LocalNetwork` class of the local network that simulates one in the process, the `WebRtcSession` and `DirectSession` classes of the direct connections over WebRTC and over UDP, the `WebTransportSession` class of the connection to a server over WebTransport, the `WebSocketServer` and `WebTransportServer` classes of servers of clients over WebSockets and WebTransport and the `UdpSession` class of a session over UDP.
class PeerBinding final {
  public:
    static void install(lua_State* L);

    // Sets `newPeer`, `newLocalNetwork`, `newWebRtcSession`, `newDirectSession`, `newWebTransportSession`, `newWebSocketServer`, `newWebTransportServer`, `newUdpSession`, `sessionKeys`, `addSharedPeer` and `findSharedPeer` on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

    // Takes the peer at index out of its Lua value, which then acts as a closed one, for what holds the peer from then on. Throws for a peer that is closed.
    [[nodiscard]] static haylen::net::Peer take(lua_State* L, int index);

    // Returns the peer at index. Throws for a peer that is closed.
    [[nodiscard]] static haylen::net::Peer& checkOpen(lua_State* L, int index = 1);

    // Pushes a peer of the session at the index, which ends with the owner of the session and which the watch of the network plugin follows, as every peer of a script is.
    static void push(lua_State* L, haylen::net::Peer peer, int session);
    [[nodiscard]] static haylen::net::PeerWatch& getWatch(lua_State* L);

    // Reads the STUN and TURN servers of the option `iceServers`, or an empty list without the option.
    [[nodiscard]] static std::vector<haylen::net::WebRtcSession::IceServer> readIceServers(lua_State* L, const lua::Options& fields);

  private:
    // Pushes the owner that the field `owner` of the table at the index names, or the default owner without one, and returns its index, or returns 0 and pushes nothing when there is neither.
    static int pushOwner(lua_State* L, int options);

    // Sets the code and the sentence of a failure on the table at the top of the stack.
    static void setFailure(lua_State* L, haylen::net::Failure::Code code, std::string_view message);

    // Pushes a copy of the options at the index without `owner`, which the transport of a plugin never sees.
    static void pushOptionsAlone(lua_State* L, int options);

    // Keeps the owner of the options at the index for the peers of the session at the top of the stack.
    static void keepOwner(lua_State* L, int options);

    // A copy of an event that a peer received, which the binding turns into a table once the peer handed every event over.
    struct Received {
        haylen::net::Peer::EventKind kind = haylen::net::Peer::EventKind::Received;
        std::uint32_t player = 0;
        haylen::net::Peer::Channel channel = haylen::net::Peer::Channel::ReliableOrdered;
        std::string data;
        std::string address;
        bool mayReturn = false;
        bool returned = false;
    };

    // A copy of an event of a WebRTC or direct session, which the binding turns into a table once the session handed every event over.
    struct Notice {
        haylen::net::SignalledSession::EventKind kind = haylen::net::SignalledSession::EventKind::Signal;
        std::uint32_t player = 0;
        haylen::net::Failure::Code code = haylen::net::Failure::Code::Failed;
        std::string message;
        std::string text;
    };

    // A copy of an event of a WebTransport or UDP session or of a WebTransport server, which the binding turns into a table once the session handed every event over.
    template <typename Kind> struct SessionNotice {
        Kind kind{};
        haylen::net::Failure::Code code = haylen::net::Failure::Code::Failed;
        std::string message;
    };

    static constexpr std::array<std::string_view, 8> kNetworkOptions{"latency", "jitter", "loss", "bandwidth", "maxReliableSize", "maxUnreliableSize", "seed", "owner"};
    // The owners of the sessions, which neither of the two keeps alive.
    static constexpr const char* kSessionOwners = "haylen.sessionOwners";
    static constexpr std::array<std::string_view, 1> kSendOptions{"channel"};
    static constexpr std::array<std::string_view, 4> kSessionOptions{"iceServers", "localAddresses", "signalTimeout", "owner"};
    static constexpr std::array<std::string_view, 7> kDirectOptions{"stunServers", "localAddresses", "maxMessageSize", "timeout", "signalTimeout", "maxPacketsPerSecond", "owner"};
    static constexpr std::array<std::string_view, 3> kIceServerFields{"urls", "username", "credential"};
    static constexpr std::array<std::string_view, 6> kTransportOptions{"url", "serverCertificateHashes", "fallbackUrl", "keepAlive", "reconnect", "owner"};
    static constexpr std::array<std::string_view, 9> kServerOptions{"host", "port", "maxMessageSize", "maxConnections", "certificateFile", "keyFile", "keepAlive", "resumeWindow", "owner"};
    static constexpr std::array<std::string_view, 10> kTransportServerOptions{"host", "port", "maxMessageSize", "maxConnections", "certificate", "certificateFile", "keyFile", "keepAlive", "resumeWindow", "owner"};
    static constexpr std::array<std::string_view, 16> kUdpOptions{"role", "host", "port", "maxMessageSize", "maxConnections", "timeout", "resumeWindow", "secretKey", "serverKey", "tokenKey", "serverName", "token", "maxHandshakesPerSecond", "maxPacketsPerSecond", "stun", "owner"};

    static void pushEvent(lua_State* L, const Received& event);

    static int newPeer(lua_State* L);
    static int addSharedPeer(lua_State* L);
    static int findSharedPeer(lua_State* L);
    static int newLocalNetwork(lua_State* L);
    static int newWebRtcSession(lua_State* L);
    [[nodiscard]] static haylen::net::WebRtcSession::IceServer readIceServer(lua_State* L, int index);
    static int newDirectSession(lua_State* L);
    template <typename Session> static int addSessionPeer(lua_State* L);
    template <typename Session> static int connect(lua_State* L);
    template <typename Session> static int signal(lua_State* L);
    template <typename Session> static int receiveSession(lua_State* L);
    template <typename Session> static void installSession(lua_State* L);
    static int newWebTransportSession(lua_State* L);
    static int addTransportPeer(lua_State* L);
    template <typename Session> static int receiveNotices(lua_State* L);
    static int newWebSocketServer(lua_State* L);
    static int newWebTransportServer(lua_State* L);
    template <typename Server> static int addServerPeer(lua_State* L);
    template <typename Server> static int getPort(lua_State* L);
    static int getCertificateHash(lua_State* L);
    static int newUdpSession(lua_State* L);
    [[nodiscard]] static std::optional<std::array<std::uint8_t, 32>> readKey(lua_State* L, const lua::Options& fields, const char* name);
    static int sessionKeys(lua_State* L);
    static int addUdpPeer(lua_State* L);
    static int getUdpPort(lua_State* L);
    static int tokenData(lua_State* L);
    static int addPeer(lua_State* L);
    static int advance(lua_State* L);
    static int getTime(lua_State* L);
    static int getLocalPlayer(lua_State* L);
    static int getRole(lua_State* L);
    static int maxMessageSize(lua_State* L);
    static int send(lua_State* L);
    static int receive(lua_State* L);
    static int stats(lua_State* L);
    static int disconnect(lua_State* L);
    static int close(lua_State* L);
};

} // namespace haylen::lua::net
