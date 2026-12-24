#pragma once

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/net/WebTransport.hpp"
#include "haylen/net/WebTransportStream.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua {

template <> struct Type<haylen::net::WebTransport> {
    static constexpr const char* kName = "haylen.WebTransport";
    using Storage = std::shared_ptr<haylen::net::WebTransport>;
};

template <> struct Type<haylen::net::WebTransportStream> {
    static constexpr const char* kName = "haylen.WebTransportStream";
    using Storage = std::shared_ptr<haylen::net::WebTransportStream>;
};

} // namespace haylen::lua

namespace haylen::lua::net {

// The WebTransport sessions of `haylen.net` with their streams, `haylen.WebTransport` and `haylen.WebTransportStream`.
class WebTransportBinding final {
  public:
    // What `transport:on` listens to.
    enum class TransportEvent : std::uint8_t {
        Connected,
        Stream,
        Datagram,
        Error,
        Closed,
    };

    // What `stream:on` listens to.
    enum class StreamEvent : std::uint8_t {
        Data,
        Finished,
        Reset,
        Stopped,
    };

    static void addFunctions(lua_State* L);
    static void install(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 4> kConnectOptions{"headers", "serverCertificateHashes", "keepAlive", "owner"};
    static constexpr std::array<std::string_view, 1> kStreamOptions{"bidirectional"};
    static constexpr std::array<std::string_view, 1> kListenerOptions{"owner"};

    // The function of a listener with the lifetime of its owner, which every signal calls the same way.
    struct Listener {
        std::shared_ptr<lua::Owners::Function> function{};
        haylen::core::Lifetime lifetime{};
        lua_State* main = nullptr;
        int owner = 0;

        template <typename Push> void call(const Push& pushArguments) const;
    };

    [[nodiscard]] static haylen::net::WebTransport& checkTransport(lua_State* L);
    [[nodiscard]] static haylen::net::WebTransportStream& checkStream(lua_State* L);
    [[nodiscard]] static std::vector<haylen::net::WebTransport::Header> readHeaders(lua_State* L, int index);
    [[nodiscard]] static Listener readListener(lua_State* L);
    static int pushConnection(lua_State* L, const Listener& listener, haylen::core::Connection connection);

    static int connectWebTransport(lua_State* L);
    static int openStream(lua_State* L);
    static int sendDatagram(lua_State* L);
    static int close(lua_State* L);
    static int onTransport(lua_State* L);
    static int getState(lua_State* L);
    static int getUrl(lua_State* L);
    static int getMaxDatagramSize(lua_State* L);
    static int getRoundTrip(lua_State* L);
    static int getBufferedAmount(lua_State* L);

    static int write(lua_State* L);
    static int finish(lua_State* L);
    static int reset(lua_State* L);
    static int onStream(lua_State* L);
    static int getId(lua_State* L);
    static int isBidirectional(lua_State* L);
    static int isReadable(lua_State* L);
    static int isWritable(lua_State* L);
};

} // namespace haylen::lua::net

namespace haylen::core {

template <> struct EnumNames<haylen::lua::net::WebTransportBinding::TransportEvent> : EnumTable<haylen::lua::net::WebTransportBinding::TransportEvent> {
    static constexpr std::array<Entry, 5> kNames{{{"connected", Value::Connected}, {"stream", Value::Stream}, {"datagram", Value::Datagram}, {"error", Value::Error}, {"closed", Value::Closed}}};
};

template <> struct EnumNames<haylen::lua::net::WebTransportBinding::StreamEvent> : EnumTable<haylen::lua::net::WebTransportBinding::StreamEvent> {
    static constexpr std::array<Entry, 4> kNames{{{"data", Value::Data}, {"finished", Value::Finished}, {"reset", Value::Reset}, {"stopped", Value::Stopped}}};
};

} // namespace haylen::core
