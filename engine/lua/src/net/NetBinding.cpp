#include "net/NetBinding.hpp"

#include <array>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/net/SocketLink.hpp"
#include "haylen/net/SocketsClient.hpp"
#include "net/CommandHistoryBinding.hpp"
#include "net/ConnectTokenBinding.hpp"
#include "net/Failures.hpp"
#include "net/LobbyBinding.hpp"
#include "net/LobbyConnectionBinding.hpp"
#include "net/LobbyServerBinding.hpp"
#include "net/MatchClockBinding.hpp"
#include "net/MessagePackBinding.hpp"
#include "net/PeerBinding.hpp"
#include "net/PeerToolsBinding.hpp"
#include "net/SignInBinding.hpp"
#include "net/StateReplicatorBinding.hpp"
#include "net/WebTransportBinding.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::net {

// Reads `reconnect = true` for the default backoff or a table that changes some of its settings.
haylen::net::WebSocket::Reconnect NetBinding::readReconnect(lua_State* L, int index) {
    haylen::net::WebSocket::Reconnect reconnect;
    if (lua_isboolean(L, index)) {
        reconnect.enabled = lua_toboolean(L, index) != 0;
        return reconnect;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kReconnectOptions});
    reconnect.enabled = true;
    fields.read("initialDelay", reconnect.initialDelay);
    fields.read("maxDelay", reconnect.maxDelay);
    fields.read("multiplier", reconnect.multiplier);
    fields.read("jitter", reconnect.jitter);
    fields.read("maxAttempts", reconnect.maxAttempts);
    return reconnect;
}

// Opens a WebSocket with `connectWebSocket(url, {protocols = {...}, maxMessageSize = bytes, connectTimeout = seconds, keepAlive = seconds, reconnect = true or {...}, owner = value})`. The socket keeps delivering events until it closes, even when the app no longer holds it, and a socket with an owner closes when the owner ends.
int NetBinding::connectWebSocket(lua_State* L) {
    std::string url = lua::Stack::read<std::string>(L, 1);
    haylen::net::WebSocket::Options options;
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kSocketOptions});
    if (fields) {
        fields->read("protocols", options.protocols);
        fields->read("maxMessageSize", options.maxMessageSize);
        fields->read("connectTimeout", options.connectTimeout);
        fields->read("keepAlive", options.keepAlive);
        if (lua_getfield(L, 2, "reconnect") != LUA_TNIL) {
            options.reconnect = readReconnect(L, lua_gettop(L));
        }

        lua_pop(L, 1);
    }

    const int owner = lua::Owners::pushNamedOwner(L, fields);

    const std::shared_ptr<haylen::net::WebSocket> socket = lua::Runtime::getEngine(L).getService<haylen::net::NetPlugin>().connectWebSocket(std::move(url), std::move(options));
    if (owner != 0) {
        lua::Owners::add(L, owner, std::make_shared<haylen::net::SocketLink>(socket));
    }

    lua::Userdata::emplace<haylen::net::WebSocket>(L, socket);
    return 1;
}

haylen::net::WebSocket& NetBinding::check(lua_State* L) {
    return lua::Userdata::check<haylen::net::WebSocket>(L, 1);
}

int NetBinding::send(lua_State* L) {
    check(L).send(lua::Stack::read<std::string_view>(L, 2));
    return 0;
}

// Sends a Lua string as a binary message, byte for byte.
int NetBinding::sendBinary(lua_State* L) {
    const std::string_view bytes = lua::Stack::read<std::string_view>(L, 2);
    check(L).sendBinary(std::span(reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()));
    return 0;
}

int NetBinding::ping(lua_State* L) {
    check(L).ping(lua_isnoneornil(L, 2) ? std::string_view{} : lua::Stack::read<std::string_view>(L, 2));
    return 0;
}

int NetBinding::close(lua_State* L) {
    const int code = lua::Stack::read<std::optional<int>>(L, 2).value_or(1000);
    check(L).close(code, lua_isnoneornil(L, 3) ? std::string_view{} : lua::Stack::read<std::string_view>(L, 3));
    return 0;
}

// Listens with `on(event, function)` to `connected`, `message` (`data`, `binary`), `pong` (`payload`), `disconnected` (`code`, `reason`), `reconnecting` (`attempt`, `delay`), `closed` (`code`, `reason`) or `error` (`{code, message}`), and returns a connection.
// A listener ends with its owner, like the listeners of events and signals, and without one it takes the default owner, which in development is the module that registers it at its top level.
int NetBinding::on(lua_State* L) {
    haylen::net::WebSocket& target = check(L);
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    const std::optional<Event> event = haylen::core::EnumNames<Event>::fromName(name);
    if (!event) {
        throw std::invalid_argument(std::format("The WebSocket has no event \"{}\". Its events are \"connected\", \"message\", \"pong\", \"disconnected\", \"reconnecting\", \"closed\" and \"error\".", name));
    }

    luaL_checktype(L, 3, LUA_TFUNCTION);
    const int owner = lua::Owners::pushOwner(L, lua::Options::find(L, 4, {kListenerOptions}));

    const haylen::core::Lifetime lifetime = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime();
    auto function = std::make_shared<lua::Owners::Function>(L, 3, owner);
    lua_State* main = lua::Runtime::getMainThread(L);

    // clang-format off
    const auto call = [function, main](const auto& pushArguments) {
        lua::Runtime::runReporting(main, [&] {
            if (function->push(main)) {
                lua::Runtime::protectedCall(main, pushArguments(main), 0);
            }
        });
    };
    // clang-format on

    haylen::core::Connection connection;
    if (event == Event::Connected) {
        connection = target.opened.connect([call] { call([](lua_State*) { return 0; }); }, {.owner = lifetime});
    } else if (event == Event::Message) {
        // clang-format off
        connection = target.received.connect([call](std::string_view data, bool binary) {
            call([&](lua_State* state) {
                lua_pushlstring(state, data.data(), data.size());
                lua_pushboolean(state, binary ? 1 : 0);
                return 2;
            });
        }, {.owner = lifetime});
        // clang-format on
    } else if (event == Event::Pong) {
        // clang-format off
        connection = target.ponged.connect([call](std::string_view payload) {
            call([&](lua_State* state) {
                lua_pushlstring(state, payload.data(), payload.size());
                return 1;
            });
        }, {.owner = lifetime});
        // clang-format on
    } else if (event == Event::Closed) {
        // clang-format off
        connection = target.closed.connect([call](int code, std::string_view reason) {
            call([&](lua_State* state) {
                lua_pushinteger(state, code);
                lua_pushlstring(state, reason.data(), reason.size());
                return 2;
            });
        }, {.owner = lifetime});
        // clang-format on
    } else if (event == Event::Disconnected) {
        // clang-format off
        connection = target.disconnected.connect([call](int code, std::string_view reason) {
            call([&](lua_State* state) {
                lua_pushinteger(state, code);
                lua_pushlstring(state, reason.data(), reason.size());
                return 2;
            });
        }, {.owner = lifetime});
        // clang-format on
    } else if (event == Event::Reconnecting) {
        // clang-format off
        connection = target.reconnecting.connect([call](int attempt, float delay) {
            call([&](lua_State* state) {
                lua_pushinteger(state, attempt);
                lua_pushnumber(state, static_cast<lua_Number>(delay));
                return 2;
            });
        }, {.owner = lifetime});
        // clang-format on
    } else {
        // clang-format off
        connection = target.failed.connect([call](const haylen::net::Failure& failure) {
            call([&](lua_State* state) {
                Failures::push(state, failure);
                return 1;
            });
        }, {.owner = lifetime});
        // clang-format on
    }

    lua::Owners::pushConnection(L, owner, std::move(connection));
    return 1;
}

int NetBinding::getState(lua_State* L) {
    lua::Stack::push(L, haylen::net::WebSocket::stateName(check(L).getState()));
    return 1;
}

int NetBinding::getUrl(lua_State* L) {
    lua::Stack::push(L, check(L).getUrl());
    return 1;
}

int NetBinding::getProtocol(lua_State* L) {
    lua::Stack::push(L, check(L).getProtocol());
    return 1;
}

int NetBinding::getAttempt(lua_State* L) {
    lua::Stack::push(L, check(L).getAttempt());
    return 1;
}

int NetBinding::getBufferedAmount(lua_State* L) {
    lua::Stack::push(L, check(L).getBufferedAmount());
    return 1;
}

int NetBinding::getRoundTrip(lua_State* L) {
    lua::Stack::push(L, check(L).getRoundTrip());
    return 1;
}

int NetBinding::openSocketCount(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getClient<haylen::net::SocketsClient>().getOpenSocketCount());
    return 1;
}

int NetBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"connectWebSocket", &lua::Binding::native<&Failures::coded<&connectWebSocket>>},
        {"openSocketCount", &lua::Binding::native<&Failures::coded<&openSocketCount>>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    MessagePackBinding::addFunctions(L);
    PeerBinding::addFunctions(L);
    PeerToolsBinding::addFunctions(L);
    ConnectTokenBinding::addFunctions(L);
    LobbyBinding::addFunctions(L);
    LobbyConnectionBinding::addFunctions(L);
    LobbyServerBinding::addFunctions(L);
    CommandHistoryBinding::addFunctions(L);
    MatchClockBinding::addFunctions(L);
    SignInBinding::addFunctions(L);
    StateReplicatorBinding::addFunctions(L);
    WebTransportBinding::addFunctions(L);
    return 1;
}

// Makes the peer of a client of a session over the socket, whose messages then reach the peer instead of the listeners of `message`.
int NetBinding::addPeer(lua_State* L) {
    haylen::net::WebSocket& socket = lua::Userdata::check<haylen::net::WebSocket>(L, 1);
    PeerBinding::push(L, socket.addPeer());
    return 1;
}

void NetBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::net::WebSocket>(L).function("send", &lua::Binding::native<&Failures::coded<&send>>).function("sendBinary", &lua::Binding::native<&Failures::coded<&sendBinary>>).function("ping", &lua::Binding::native<&Failures::coded<&ping>>).function("close", &lua::Binding::native<&Failures::coded<&close>>).function("on", &lua::Binding::native<&Failures::coded<&on>>).function("addPeer", &lua::Binding::native<&Failures::coded<&addPeer>>).property("state", &lua::Binding::native<&Failures::coded<&getState>>).property("url", &lua::Binding::native<&Failures::coded<&getUrl>>).property("protocol", &lua::Binding::native<&Failures::coded<&getProtocol>>).property("attempt", &lua::Binding::native<&Failures::coded<&getAttempt>>).property("bufferedAmount", &lua::Binding::native<&Failures::coded<&getBufferedAmount>>).property("roundTrip", &lua::Binding::native<&Failures::coded<&getRoundTrip>>).install();
    MessagePackBinding::install(L);
    PeerBinding::install(L);
    PeerToolsBinding::install(L);
    LobbyBinding::install(L);
    LobbyConnectionBinding::install(L);
    LobbyServerBinding::install(L);
    CommandHistoryBinding::install(L);
    MatchClockBinding::install(L);
    StateReplicatorBinding::install(L);
    WebTransportBinding::install(L);
    lua::Binding::preload(L, "haylen.net", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::net
