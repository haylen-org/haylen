#pragma once

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <string_view>

#include "haylen/core/EnumTable.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/net/WebSocket.hpp"

namespace haylen::lua {

template <> struct Type<haylen::net::WebSocket> {
    static constexpr const char* kName = "haylen.WebSocket";
    using Storage = std::shared_ptr<haylen::net::WebSocket>;
};

} // namespace haylen::lua

namespace haylen::lua::net {

// Installs `haylen.net`, which opens WebSockets and local networks, with the `WebSocket` class and the classes of the peers.
class NetBinding final {
  public:
    // Reads the option `reconnect` of a connection at the index, `true` for the default waits or a table that changes some of them.
    [[nodiscard]] static haylen::net::WebSocket::Reconnect readReconnect(lua_State* L, int index);

    // What `socket:on` listens to.
    enum class Event : std::uint8_t {
        Connected,
        Message,
        Pong,
        Disconnected,
        Reconnecting,
        Closed,
        Error,
    };

    static void install(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 6> kSocketOptions{"protocols", "maxMessageSize", "connectTimeout", "keepAlive", "reconnect", "owner"};
    static constexpr std::array<std::string_view, 5> kReconnectOptions{"initialDelay", "maxDelay", "multiplier", "jitter", "maxAttempts"};
    static constexpr std::array<std::string_view, 1> kListenerOptions{"owner"};

    [[nodiscard]] static haylen::net::WebSocket& check(lua_State* L);

    static int connectWebSocket(lua_State* L);
    static int openSocketCount(lua_State* L);
    static int send(lua_State* L);
    static int sendBinary(lua_State* L);
    static int ping(lua_State* L);
    static int close(lua_State* L);
    static int on(lua_State* L);
    static int getState(lua_State* L);
    static int getUrl(lua_State* L);
    static int getProtocol(lua_State* L);
    static int getAttempt(lua_State* L);
    static int getBufferedAmount(lua_State* L);
    static int getRoundTrip(lua_State* L);
    static int addPeer(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::net

namespace haylen::core {

template <> struct EnumNames<haylen::lua::net::NetBinding::Event> : EnumTable<haylen::lua::net::NetBinding::Event> {
    static constexpr std::array<Entry, 7> kNames{{{"connected", Value::Connected}, {"message", Value::Message}, {"pong", Value::Pong}, {"disconnected", Value::Disconnected}, {"reconnecting", Value::Reconnecting}, {"closed", Value::Closed}, {"error", Value::Error}}};
};

} // namespace haylen::core
