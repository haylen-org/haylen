#include "net/WebTransportBinding.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/net/WebTransportLink.hpp"
#include "net/Failures.hpp"

namespace haylen::lua::net {

// Runs the function while its owner lasts, with the arguments that the callback pushes and counts.
template <typename Push> void WebTransportBinding::Listener::call(const Push& pushArguments) const {
    // clang-format off
    lua::Runtime::runReporting(main, [&] {
        if (function->push(main)) {
            lua::Runtime::protectedCall(main, pushArguments(main), 0);
        }
    });
    // clang-format on
}

haylen::net::WebTransport& WebTransportBinding::checkTransport(lua_State* L) {
    return lua::Userdata::check<haylen::net::WebTransport>(L, 1);
}

haylen::net::WebTransportStream& WebTransportBinding::checkStream(lua_State* L) {
    return lua::Userdata::check<haylen::net::WebTransportStream>(L, 1);
}

// Reads a table of the values of the headers by their names. The names of a Lua table have no order, so the request carries them sorted.
std::vector<haylen::net::WebTransport::Header> WebTransportBinding::readHeaders(lua_State* L, int index) {
    const int table = lua_absindex(L, index);
    luaL_checktype(L, table, LUA_TTABLE);
    std::vector<haylen::net::WebTransport::Header> headers;
    lua_pushnil(L);
    while (lua_next(L, table) != 0) {
        if (lua_type(L, -2) != LUA_TSTRING || lua_type(L, -1) != LUA_TSTRING) {
            throw std::invalid_argument("The headers of a WebTransport session are a table with a string for the name and the value of each one.");
        }

        headers.push_back({.name = lua::Stack::read<std::string>(L, -2), .value = lua::Stack::read<std::string>(L, -1)});
        lua_pop(L, 1);
    }

    std::ranges::sort(headers, {}, &haylen::net::WebTransport::Header::name);
    return headers;
}

// Opens a session with `connectWebTransport(url, {headers = {...}, serverCertificateHashes = {...}, keepAlive = seconds, owner = value})`. The session keeps delivering events until it closes, even when the app no longer holds it, and a session with an owner closes when the owner ends.
int WebTransportBinding::connectWebTransport(lua_State* L) {
    std::string url = lua::Stack::read<std::string>(L, 1);
    haylen::net::WebTransport::Options options;
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kConnectOptions});
    if (fields) {
        fields->read("serverCertificateHashes", options.serverCertificateHashes);
        fields->read("keepAlive", options.keepAlive);
        if (fields->push("headers")) {
            options.headers = readHeaders(L, -1);
            lua_pop(L, 1);
        }
    }

    const int owner = lua::Owners::pushOwner(L, fields);
    const std::shared_ptr<haylen::net::WebTransport> transport = lua::Runtime::getEngine(L).getService<haylen::net::NetPlugin>().connectWebTransport(std::move(url), std::move(options));
    if (owner != 0) {
        lua::Owners::add(L, owner, std::make_shared<haylen::net::WebTransportLink>(transport));
    }

    lua::Userdata::emplace<haylen::net::WebTransport>(L, transport);
    lua::Owners::hold(L, owner);
    return 1;
}

// Opens a stream with `openStream({bidirectional = true or false})`, which both sides write on unless the option says otherwise.
int WebTransportBinding::openStream(lua_State* L) {
    haylen::net::WebTransport& transport = checkTransport(L);
    haylen::net::WebTransport::StreamOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kStreamOptions})) {
        fields->read("bidirectional", options.bidirectional);
    }

    lua::Userdata::emplace<haylen::net::WebTransportStream>(L, transport.openStream(options));
    return 1;
}

int WebTransportBinding::sendDatagram(lua_State* L) {
    checkTransport(L).sendDatagram(std::as_bytes(std::span(lua::Stack::read<std::string_view>(L, 2))));
    return 0;
}

int WebTransportBinding::close(lua_State* L) {
    const std::uint32_t code = lua::Stack::read<std::optional<std::uint32_t>>(L, 2).value_or(0);
    checkTransport(L).close(code, lua_isnoneornil(L, 3) ? std::string_view{} : lua::Stack::read<std::string_view>(L, 3));
    return 0;
}

// A listener ends with its owner, like the listeners of events and signals, and without one it takes the default owner, which in development is the module that registers it at its top level.
WebTransportBinding::Listener WebTransportBinding::readListener(lua_State* L) {
    luaL_checktype(L, 3, LUA_TFUNCTION);
    Listener listener;
    listener.owner = lua::Owners::pushOwner(L, lua::Options::find(L, 4, {kListenerOptions}));
    listener.lifetime = listener.owner != 0 ? lua::Owners::getLifetime(L, listener.owner) : haylen::core::Lifetime();
    listener.function = std::make_shared<lua::Owners::Function>(L, 3, listener.owner);
    listener.main = lua::Runtime::getMainThread(L);
    return listener;
}

int WebTransportBinding::pushConnection(lua_State* L, const Listener& listener, haylen::core::Connection connection) {
    lua::Owners::pushConnection(L, listener.owner, std::move(connection));
    return 1;
}

// Listens with `on(event, function)` to `connected`, `stream` (`stream`), `datagram` (`bytes`), `error` (`{code, message}`) or `closed` (`code`, `reason`), and returns a connection.
int WebTransportBinding::onTransport(lua_State* L) {
    haylen::net::WebTransport& transport = checkTransport(L);
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    const std::optional<TransportEvent> event = haylen::core::EnumNames<TransportEvent>::fromName(name);
    if (!event) {
        throw std::invalid_argument(std::format("The WebTransport session has no event \"{}\". Its events are \"connected\", \"stream\", \"datagram\", \"error\" and \"closed\".", name));
    }

    const Listener listener = readListener(L);

    // clang-format off
    if (event == TransportEvent::Connected) {
        return pushConnection(L, listener, transport.opened.connect([listener] {
            listener.call([](lua_State*) { return 0; });
        }, {.owner = listener.lifetime}));
    }

    if (event == TransportEvent::Stream) {
        return pushConnection(L, listener, transport.streamOpened.connect([listener](const std::shared_ptr<haylen::net::WebTransportStream>& stream) {
            listener.call([&](lua_State* state) {
                lua::Userdata::emplace<haylen::net::WebTransportStream>(state, stream);
                return 1;
            });
        }, {.owner = listener.lifetime}));
    }

    if (event == TransportEvent::Datagram) {
        return pushConnection(L, listener, transport.datagramReceived.connect([listener](std::span<const std::byte> data) {
            listener.call([&](lua_State* state) {
                lua_pushlstring(state, reinterpret_cast<const char*>(data.data()), data.size());
                return 1;
            });
        }, {.owner = listener.lifetime}));
    }

    if (event == TransportEvent::Error) {
        return pushConnection(L, listener, transport.failed.connect([listener](const haylen::net::Failure& failure) {
            listener.call([&](lua_State* state) {
                Failures::push(state, failure);
                return 1;
            });
        }, {.owner = listener.lifetime}));
    }

    return pushConnection(L, listener, transport.closed.connect([listener](std::uint32_t code, std::string_view reason) {
        listener.call([&](lua_State* state) {
            lua::Stack::push(state, code);
            lua::Stack::push(state, reason);
            return 2;
        });
    }, {.owner = listener.lifetime}));
    // clang-format on
}

int WebTransportBinding::getState(lua_State* L) {
    lua::Stack::push(L, checkTransport(L).getState());
    return 1;
}

int WebTransportBinding::getUrl(lua_State* L) {
    lua::Stack::push(L, checkTransport(L).getUrl());
    return 1;
}

int WebTransportBinding::getMaxDatagramSize(lua_State* L) {
    lua::Stack::push(L, checkTransport(L).getMaxDatagramSize());
    return 1;
}

int WebTransportBinding::getRoundTrip(lua_State* L) {
    lua::Stack::push(L, checkTransport(L).getRoundTrip());
    return 1;
}

int WebTransportBinding::getBufferedAmount(lua_State* L) {
    lua::Stack::push(L, checkTransport(L).getBufferedAmount());
    return 1;
}

int WebTransportBinding::write(lua_State* L) {
    checkStream(L).write(std::as_bytes(std::span(lua::Stack::read<std::string_view>(L, 2))));
    return 0;
}

int WebTransportBinding::finish(lua_State* L) {
    checkStream(L).finish();
    return 0;
}

int WebTransportBinding::reset(lua_State* L) {
    checkStream(L).reset(lua::Stack::read<std::optional<std::uint32_t>>(L, 2).value_or(0));
    return 0;
}

// Listens with `on(event, function)` to `data` (`bytes`), `finished`, `reset` (`code`) or `stopped` (`code`), and returns a connection.
int WebTransportBinding::onStream(lua_State* L) {
    haylen::net::WebTransportStream& stream = checkStream(L);
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    const std::optional<StreamEvent> event = haylen::core::EnumNames<StreamEvent>::fromName(name);
    if (!event) {
        throw std::invalid_argument(std::format("The WebTransport stream has no event \"{}\". Its events are \"data\", \"finished\", \"reset\" and \"stopped\".", name));
    }

    const Listener listener = readListener(L);

    // clang-format off
    if (event == StreamEvent::Data) {
        return pushConnection(L, listener, stream.received.connect([listener](std::span<const std::byte> data) {
            listener.call([&](lua_State* state) {
                lua_pushlstring(state, reinterpret_cast<const char*>(data.data()), data.size());
                return 1;
            });
        }, {.owner = listener.lifetime}));
    }

    if (event == StreamEvent::Finished) {
        return pushConnection(L, listener, stream.finished.connect([listener] {
            listener.call([](lua_State*) { return 0; });
        }, {.owner = listener.lifetime}));
    }

    haylen::core::Signal<std::uint32_t>& ended = event == StreamEvent::Reset ? stream.aborted : stream.stopped;
    return pushConnection(L, listener, ended.connect([listener](std::uint32_t code) {
        listener.call([&](lua_State* state) {
            lua::Stack::push(state, code);
            return 1;
        });
    }, {.owner = listener.lifetime}));
    // clang-format on
}

int WebTransportBinding::getId(lua_State* L) {
    lua::Stack::push(L, checkStream(L).getId());
    return 1;
}

int WebTransportBinding::isBidirectional(lua_State* L) {
    lua::Stack::push(L, checkStream(L).isBidirectional());
    return 1;
}

int WebTransportBinding::isReadable(lua_State* L) {
    lua::Stack::push(L, checkStream(L).isReadable());
    return 1;
}

int WebTransportBinding::isWritable(lua_State* L) {
    lua::Stack::push(L, checkStream(L).isWritable());
    return 1;
}

void WebTransportBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"connectWebTransport", &lua::Binding::native<&Failures::coded<&connectWebTransport>>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

void WebTransportBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::net::WebTransport>(L).function("openStream", &lua::Binding::native<&Failures::coded<&openStream>>).function("sendDatagram", &lua::Binding::native<&Failures::coded<&sendDatagram>>).function("close", &lua::Binding::native<&Failures::coded<&close>>).function("on", &lua::Binding::native<&Failures::coded<&onTransport>>).property("state", &lua::Binding::native<&Failures::coded<&getState>>).property("url", &lua::Binding::native<&Failures::coded<&getUrl>>).property("maxDatagramSize", &lua::Binding::native<&Failures::coded<&getMaxDatagramSize>>).property("roundTrip", &lua::Binding::native<&Failures::coded<&getRoundTrip>>).property("bufferedAmount", &lua::Binding::native<&Failures::coded<&getBufferedAmount>>).install();
    lua::ClassBuilder<haylen::net::WebTransportStream>(L).function("write", &lua::Binding::native<&Failures::coded<&write>>).function("finish", &lua::Binding::native<&Failures::coded<&finish>>).function("reset", &lua::Binding::native<&Failures::coded<&reset>>).function("on", &lua::Binding::native<&Failures::coded<&onStream>>).property("id", &lua::Binding::native<&Failures::coded<&getId>>).property("bidirectional", &lua::Binding::native<&Failures::coded<&isBidirectional>>).property("readable", &lua::Binding::native<&Failures::coded<&isReadable>>).property("writable", &lua::Binding::native<&Failures::coded<&isWritable>>).install();
}

} // namespace haylen::lua::net
