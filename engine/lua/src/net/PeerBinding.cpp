#include "net/PeerBinding.hpp"

#include <array>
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
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "net/ConnectTokenBinding.hpp"
#include "net/Failures.hpp"
#include "net/NetBinding.hpp"
#include "net/PeerToolsBinding.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::net {

// Makes a local network with `newLocalNetwork({latency = seconds, jitter = seconds, loss = share, bandwidth = bytes, maxReliableSize = bytes, maxUnreliableSize = bytes, seed = number, owner = owner})`.
int PeerBinding::newLocalNetwork(lua_State* L) {
    haylen::net::LocalNetwork::Options options;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        const lua::Options fields(L, 1, {kNetworkOptions});
        fields.read("latency", options.latency);
        fields.read("jitter", options.jitter);
        fields.read("loss", options.loss);
        fields.read("bandwidth", options.bandwidth);
        fields.read("maxReliableSize", options.maxReliableSize);
        fields.read("maxUnreliableSize", options.maxUnreliableSize);
        fields.read("seed", options.seed);
    }

    lua::Userdata::emplace<haylen::net::LocalNetwork>(L, haylen::net::LocalNetwork::create(options));
    keepOwner(L, 1);
    return 1;
}

// Opens a peer of the transport that a plugin added with `newPeer(transport, role, options)`, whose options the transport documents besides `owner`, which ends the peer and which the transport never sees.
int PeerBinding::newPeer(lua_State* L) {
    const std::string transport = lua::Stack::read<std::string>(L, 1);
    const auto role = lua::Stack::read<haylen::net::Peer::Role>(L, 2);
    lua_settop(L, 3);
    const int owner = pushOwner(L, 3);
    if (lua_istable(L, 3)) {
        pushOptionsAlone(L, 3);
        lua_replace(L, 3);
    }

    const haylen::core::Variant options = lua::VariantConverter::read(L, 3, haylen::core::Variant::Kind::Map);
    const haylen::core::Lifetime lifetime = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime();
    lua::Userdata::emplace<haylen::net::Peer>(L, lua::Runtime::getEngine(L).getService<haylen::net::NetPlugin>().openPeer(transport, role, options, lifetime));
    lua::Owners::hold(L, owner);
    return 1;
}

int PeerBinding::pushOwner(lua_State* L, int options) {
    if (lua_istable(L, options)) {
        if (lua_getfield(L, options, "owner") != LUA_TNIL) {
            lua::Owners::checkOwner(L, lua_gettop(L));
            return lua_gettop(L);
        }

        lua_pop(L, 1);
    }

    return lua::Owners::pushDefault(L);
}

void PeerBinding::pushOptionsAlone(lua_State* L, int options) {
    lua_newtable(L);
    lua_pushnil(L);
    while (lua_next(L, options) != 0) {
        lua_pushvalue(L, -2);
        lua_insert(L, -2);
        lua_rawset(L, -4);
    }

    lua_pushnil(L);
    lua_setfield(L, -2, "owner");
}

void PeerBinding::keepOwner(lua_State* L, int options) {
    const int session = lua_gettop(L);
    const int owner = pushOwner(L, options);
    if (owner != 0) {
        lua::Owners::pushWeakTable(L, kSessionOwners, "kv");
        lua_pushvalue(L, session);
        lua_pushvalue(L, owner);
        lua_rawset(L, -3);
        lua_pushvalue(L, session);
        lua::Owners::hold(L, owner);
    }

    lua_settop(L, session);
}

// Shares a peer with the plugins of the app with `addSharedPeer(name, peer, {owner = owner})` until the connection that it returns disconnects, the owner ends or the peer closes.
int PeerBinding::addSharedPeer(lua_State* L) {
    const std::string name = lua::Stack::read<std::string>(L, 1);
    const haylen::net::Peer& peer = checkOpen(L, 2);
    const lua::Owners::Listener owner = lua::Owners::readOwner(L, 3);
    lua::Owners::pushConnection(L, owner, lua::Runtime::getEngine(L).getService<haylen::net::NetPlugin>().addSharedPeer(name, peer, owner.lifetime));
    return 1;
}

// Finds the peer that a plugin or the app shares under the name, or `nil` while nobody shares one.
int PeerBinding::findSharedPeer(lua_State* L) {
    std::optional<haylen::net::Peer> peer = lua::Runtime::getEngine(L).getService<haylen::net::NetPlugin>().findSharedPeer(lua::Stack::read<std::string_view>(L, 1));
    if (!peer) {
        lua_pushnil(L);
        return 1;
    }

    lua::Userdata::emplace<haylen::net::Peer>(L, *std::move(peer));
    return 1;
}

int PeerBinding::addPeer(lua_State* L) {
    haylen::net::LocalNetwork& network = lua::Userdata::check<haylen::net::LocalNetwork>(L, 1);
    const auto role = lua::Stack::read<haylen::net::Peer::Role>(L, 2);
    push(L, network.addPeer(role), 1);
    return 1;
}

int PeerBinding::advance(lua_State* L) {
    lua::Userdata::check<haylen::net::LocalNetwork>(L, 1).advance(lua::Stack::read<double>(L, 2));
    return 0;
}

int PeerBinding::getTime(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::net::LocalNetwork>(L, 1).getTime());
    return 1;
}

// Makes a session of WebRTC connections with `newWebRtcSession({iceServers = {{urls = {...}, username = text, credential = text}}, localAddresses = flag, signalTimeout = seconds, owner = owner})`.
int PeerBinding::newWebRtcSession(lua_State* L) {
    haylen::net::WebRtcSession::Options options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kSessionOptions})) {
        options.iceServers = readIceServers(L, *fields);
        fields->read("localAddresses", options.localAddresses);
        fields->read("signalTimeout", options.signalTimeout);
    }

    lua::Userdata::emplace<haylen::net::WebRtcSession>(L, lua::Runtime::getEngine(L).getService<haylen::net::NetPlugin>().createWebRtcSession(options));
    keepOwner(L, 1);
    return 1;
}

std::vector<haylen::net::WebRtcSession::IceServer> PeerBinding::readIceServers(lua_State* L, const lua::Options& fields) {
    std::vector<haylen::net::WebRtcSession::IceServer> servers;
    if (!fields.push("iceServers")) {
        return servers;
    }

    lua::Table::requireType(L, "iceServers", LUA_TTABLE);
    const int list = lua_gettop(L);
    const lua_Unsigned count = lua_rawlen(L, list);
    for (lua_Unsigned place = 1; place <= count; ++place) {
        lua_rawgeti(L, list, static_cast<lua_Integer>(place));
        servers.push_back(readIceServer(L, lua_gettop(L)));
        lua_pop(L, 1);
    }

    lua_pop(L, 1);
    return servers;
}

haylen::net::WebRtcSession::IceServer PeerBinding::readIceServer(lua_State* L, int index) {
    if (!lua_istable(L, index)) {
        throw std::invalid_argument("Every item of \"iceServers\" is a table with \"urls\" and, for a TURN server, \"username\" and \"credential\".");
    }

    haylen::net::WebRtcSession::IceServer server;
    const lua::Options fields(L, index, {kIceServerFields});
    fields.read("urls", server.urls);
    fields.read("username", server.username);
    fields.read("credential", server.credential);
    return server;
}

// Makes a session of direct connections over UDP with `newDirectSession({iceServers = {{urls = {...}}}, localAddresses = flag, maxMessageSize = bytes, timeout = seconds, signalTimeout = seconds, maxPacketsPerSecond = count, owner = owner})`.
int PeerBinding::newDirectSession(lua_State* L) {
    haylen::net::DirectSession::Options options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kDirectOptions})) {
        options.iceServers = readIceServers(L, *fields);
        fields->read("localAddresses", options.localAddresses);
        fields->read("maxMessageSize", options.maxMessageSize);
        fields->read("timeout", options.timeout);
        fields->read("signalTimeout", options.signalTimeout);
        fields->read("maxPacketsPerSecond", options.maxPacketsPerSecond);
    }

    lua::Userdata::emplace<haylen::net::DirectSession>(L, lua::Runtime::getEngine(L).getService<haylen::net::NetPlugin>().createDirectSession(std::move(options)));
    keepOwner(L, 1);
    return 1;
}

template <typename Session> int PeerBinding::addSessionPeer(lua_State* L) {
    Session& session = lua::Userdata::check<Session>(L, 1);
    const auto role = lua::Stack::read<haylen::net::Peer::Role>(L, 2);
    const auto player = lua::Stack::read<std::uint32_t>(L, 3);
    push(L, session.addPeer(role, player), 1);
    return 1;
}

template <typename Session> int PeerBinding::connect(lua_State* L) {
    lua::Userdata::check<Session>(L, 1).connect(lua::Stack::read<std::uint32_t>(L, 2));
    return 0;
}

template <typename Session> int PeerBinding::signal(lua_State* L) {
    Session& session = lua::Userdata::check<Session>(L, 1);
    session.signal(lua::Stack::read<std::uint32_t>(L, 2), lua::Stack::read<std::string_view>(L, 3));
    return 0;
}

void PeerBinding::setFailure(lua_State* L, haylen::net::Failure::Code code, std::string_view message) {
    lua::Stack::push(L, code);
    lua_setfield(L, -2, "code");
    lua::Stack::push(L, message);
    lua_setfield(L, -2, "message");
}

// Answers the list of the signals and failures since the last call, which the session hands over before any of them becomes a table.
template <typename Session> int PeerBinding::receiveSession(lua_State* L) {
    Session& session = lua::Userdata::check<Session>(L, 1);
    std::vector<Notice> notices;
    // clang-format off
    session.receive([&notices](const haylen::net::SignalledSession::Event& event) {
        notices.push_back(Notice{.kind = event.kind, .player = event.player, .code = event.code, .message = std::string(event.message), .text = std::string(event.text)});
    });
    // clang-format on

    lua_createtable(L, static_cast<int>(notices.size()), 0);
    for (std::size_t index = 0; index < notices.size(); ++index) {
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, notices[index].kind);
        lua_setfield(L, -2, "kind");
        lua::Stack::push(L, notices[index].player);
        lua_setfield(L, -2, "player");
        if (notices[index].kind == decltype(notices[index].kind)::Failed) {
            setFailure(L, notices[index].code, notices[index].message);
        } else {
            lua::Stack::push(L, std::string_view(notices[index].text));
            lua_setfield(L, -2, "text");
        }

        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Makes the session of a connection to a server over WebTransport with `newWebTransportSession({url = text, serverCertificateHashes = {...}, fallbackUrl = text, keepAlive = seconds, reconnect = true or {...}, owner = owner})`.
int PeerBinding::newWebTransportSession(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kTransportOptions});
    haylen::net::WebTransportSession::Options options;
    fields.read("url", options.url);
    fields.read("serverCertificateHashes", options.serverCertificateHashes);
    fields.read("fallbackUrl", options.fallbackUrl);
    fields.read("keepAlive", options.keepAlive);
    if (lua_getfield(L, 1, "reconnect") != LUA_TNIL) {
        options.reconnect = NetBinding::readReconnect(L, lua_gettop(L));
    }

    lua_pop(L, 1);
    lua::Userdata::emplace<haylen::net::WebTransportSession>(L, lua::Runtime::getEngine(L).getService<haylen::net::NetPlugin>().createWebTransportSession(std::move(options)));
    keepOwner(L, 1);
    return 1;
}

int PeerBinding::addTransportPeer(lua_State* L) {
    haylen::net::WebTransportSession& session = lua::Userdata::check<haylen::net::WebTransportSession>(L, 1);
    push(L, session.addPeer(), 1);
    return 1;
}

// Answers the list of the failures and the close of the session since the last call, which the session hands over before any of them becomes a table.
template <typename Session> int PeerBinding::receiveNotices(lua_State* L) {
    using Notice = SessionNotice<typename Session::EventKind>;
    Session& session = lua::Userdata::check<Session>(L, 1);
    std::vector<Notice> notices;
    // clang-format off
    session.receive([&notices](const typename Session::Event& event) {
        notices.push_back(Notice{.kind = event.kind, .code = event.code, .message = std::string(event.message)});
    });
    // clang-format on

    lua_createtable(L, static_cast<int>(notices.size()), 0);
    for (std::size_t index = 0; index < notices.size(); ++index) {
        lua_createtable(L, 0, 2);
        lua::Stack::push(L, notices[index].kind);
        lua_setfield(L, -2, "kind");
        if (notices[index].kind == decltype(notices[index].kind)::Failed) {
            setFailure(L, notices[index].code, notices[index].message);
        } else {
            lua::Stack::push(L, std::string_view(notices[index].message));
            lua_setfield(L, -2, "message");
        }

        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Makes a WebSocket server with `newWebSocketServer({host = address, port = number, maxMessageSize = bytes, maxConnections = count, certificateFile = path, keyFile = path, keepAlive = seconds, resumeWindow = seconds, owner = owner})`, which listens once its peer is added.
int PeerBinding::newWebSocketServer(lua_State* L) {
    haylen::net::WebSocketServer::Options options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kServerOptions})) {
        fields->read("host", options.host);
        fields->read("port", options.port);
        fields->read("maxMessageSize", options.maxMessageSize);
        fields->read("maxConnections", options.maxConnections);
        fields->read("certificateFile", options.certificateFile);
        fields->read("keyFile", options.keyFile);
        fields->read("keepAlive", options.keepAlive);
        fields->read("resumeWindow", options.resumeWindow);
    }

    lua::Userdata::emplace<haylen::net::WebSocketServer>(L, lua::Runtime::getEngine(L).getService<haylen::net::NetPlugin>().createWebSocketServer(options));
    keepOwner(L, 1);
    return 1;
}

// Makes a WebTransport server with `newWebTransportServer({host = address, port = number, maxMessageSize = bytes, maxConnections = count, certificate = "files" or "development", certificateFile = path, keyFile = path, keepAlive = seconds, resumeWindow = seconds, owner = owner})`, which listens once its peer is added.
int PeerBinding::newWebTransportServer(lua_State* L) {
    haylen::net::WebTransportServer::Options options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kTransportServerOptions})) {
        fields->read("host", options.host);
        fields->read("port", options.port);
        fields->read("maxMessageSize", options.maxMessageSize);
        fields->read("maxConnections", options.maxConnections);
        fields->read("certificate", options.certificate);
        fields->read("certificateFile", options.certificateFile);
        fields->read("keyFile", options.keyFile);
        fields->read("keepAlive", options.keepAlive);
        fields->read("resumeWindow", options.resumeWindow);
    }

    lua::Userdata::emplace<haylen::net::WebTransportServer>(L, lua::Runtime::getEngine(L).getService<haylen::net::NetPlugin>().createWebTransportServer(std::move(options)));
    keepOwner(L, 1);
    return 1;
}

template <typename Server> int PeerBinding::addServerPeer(lua_State* L) {
    Server& server = lua::Userdata::check<Server>(L, 1);
    push(L, server.addPeer(), 1);
    return 1;
}

template <typename Server> int PeerBinding::getPort(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Server>(L, 1).getPort());
    return 1;
}

int PeerBinding::getCertificateHash(lua_State* L) {
    const std::string hash = lua::Userdata::check<haylen::net::WebTransportServer>(L, 1).getCertificateHash();
    lua::Stack::push(L, std::string_view(hash));
    return 1;
}

// Makes a session over UDP with `newUdpSession({role = 'server' or 'client', host = address, port = number, ...})`, whose keys and token are strings of bytes, and which binds its socket once its peer is added.
int PeerBinding::newUdpSession(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kUdpOptions});
    haylen::net::UdpSession::Options options;
    fields.read("role", options.role);
    fields.read("host", options.host);
    fields.read("port", options.port);
    fields.read("maxMessageSize", options.maxMessageSize);
    fields.read("maxConnections", options.maxConnections);
    fields.read("timeout", options.timeout);
    fields.read("resumeWindow", options.resumeWindow);
    options.secretKey = readKey(L, fields, "secretKey");
    options.serverKey = readKey(L, fields, "serverKey");
    options.tokenKey = readKey(L, fields, "tokenKey");
    fields.read("serverName", options.serverName);
    std::string token;
    fields.read("token", token);
    const std::span<const std::byte> tokenBytes = std::as_bytes(std::span(token));
    options.token.assign(tokenBytes.begin(), tokenBytes.end());
    fields.read("maxHandshakesPerSecond", options.maxHandshakesPerSecond);
    fields.read("maxPacketsPerSecond", options.maxPacketsPerSecond);
    fields.read("stun", options.stun);
    lua::Userdata::emplace<haylen::net::UdpSession>(L, lua::Runtime::getEngine(L).getService<haylen::net::NetPlugin>().createUdpSession(std::move(options)));
    keepOwner(L, 1);
    return 1;
}

std::optional<std::array<std::uint8_t, 32>> PeerBinding::readKey(lua_State* L, const lua::Options& fields, const char* name) {
    if (!fields.push(name)) {
        return std::nullopt;
    }

    const std::array<std::uint8_t, 32> key = ConnectTokenBinding::toKey(lua::Stack::read<std::string_view>(L, -1), name);
    lua_pop(L, 1);
    return key;
}

int PeerBinding::sessionKeys(lua_State* L) {
    const haylen::net::UdpSession::KeyPair pair = haylen::net::UdpSession::makeKeyPair();
    ConnectTokenBinding::pushKeyPair(L, pair.secretKey, pair.publicKey);
    return 1;
}

// Answers the data of the connect token that a client joined with as a string of bytes, which is empty without a token.
int PeerBinding::tokenData(lua_State* L) {
    haylen::net::UdpSession& session = lua::Userdata::check<haylen::net::UdpSession>(L, 1);
    const std::span<const std::byte> data = session.getTokenData(lua::Stack::read<std::uint32_t>(L, 2));
    lua::Stack::push(L, std::string_view(reinterpret_cast<const char*>(data.data()), data.size()));
    return 1;
}

int PeerBinding::addUdpPeer(lua_State* L) {
    haylen::net::UdpSession& session = lua::Userdata::check<haylen::net::UdpSession>(L, 1);
    push(L, session.addPeer(), 1);
    return 1;
}

int PeerBinding::getUdpPort(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::net::UdpSession>(L, 1).getPort());
    return 1;
}

haylen::net::Peer& PeerBinding::checkOpen(lua_State* L, int index) {
    haylen::net::Peer& peer = lua::Userdata::check<haylen::net::Peer>(L, index);
    if (!peer.getClient().isPresent()) {
        throw haylen::net::Failure::makeError(haylen::net::Failure::Code::NotOpen, "The peer is closed.");
    }

    return peer;
}

haylen::net::Peer PeerBinding::take(lua_State* L, int index) {
    return std::move(checkOpen(L, index));
}

haylen::net::PeerWatch& PeerBinding::getWatch(lua_State* L) {
    return lua::Runtime::getEngine(L).getService<haylen::net::NetPlugin>().getPeerWatch();
}

void PeerBinding::push(lua_State* L, haylen::net::Peer peer, int session) {
    haylen::core::Lifetime owner;
    lua::Owners::pushWeakTable(L, kSessionOwners, "kv");
    lua_pushvalue(L, session);
    if (lua_rawget(L, -2) != LUA_TNIL) {
        owner = lua::Owners::getLifetime(L, lua_gettop(L));
    }

    lua_pop(L, 2);
    lua::Userdata::emplace<haylen::net::Peer>(L, getWatch(L).watch(std::move(peer), {}, owner));
}

int PeerBinding::getLocalPlayer(lua_State* L) {
    lua::Stack::push(L, checkOpen(L).getLocalPlayer());
    return 1;
}

int PeerBinding::getRole(lua_State* L) {
    lua::Stack::push(L, checkOpen(L).getRole());
    return 1;
}

int PeerBinding::maxMessageSize(lua_State* L) {
    const haylen::net::Peer& peer = checkOpen(L);
    lua::Stack::push(L, peer.getMaxMessageSize(lua::Stack::read<haylen::net::Peer::Channel>(L, 2)));
    return 1;
}

// Sends a Lua string byte for byte with `send(player, data, {channel = name})`, on the channel `reliableOrdered` unless the options name another.
int PeerBinding::send(lua_State* L) {
    const haylen::net::Peer& peer = checkOpen(L);
    const auto player = lua::Stack::read<std::uint32_t>(L, 2);
    const std::string_view data = lua::Stack::read<std::string_view>(L, 3);
    haylen::net::Peer::Channel channel = haylen::net::Peer::Channel::ReliableOrdered;
    if (!lua_isnoneornil(L, 4)) {
        luaL_checktype(L, 4, LUA_TTABLE);
        const lua::Options fields(L, 4, {kSendOptions});
        fields.read("channel", channel);
    }

    peer.send(player, channel, std::as_bytes(std::span(data.data(), data.size())));
    return 0;
}

void PeerBinding::pushEvent(lua_State* L, const Received& event) {
    lua_createtable(L, 0, 4);
    lua::Stack::push(L, event.kind);
    lua_setfield(L, -2, "kind");
    lua::Stack::push(L, event.player);
    lua_setfield(L, -2, "player");
    if (!event.address.empty()) {
        lua::Stack::push(L, std::string_view(event.address));
        lua_setfield(L, -2, "address");
    }

    if (event.kind == haylen::net::Peer::EventKind::Left) {
        lua::Stack::push(L, event.mayReturn);
        lua_setfield(L, -2, "mayReturn");
        return;
    }

    if (event.kind == haylen::net::Peer::EventKind::Joined) {
        lua::Stack::push(L, event.returned);
        lua_setfield(L, -2, "returned");
        return;
    }

    lua::Stack::push(L, event.channel);
    lua_setfield(L, -2, "channel");
    lua::Stack::push(L, std::string_view(event.data));
    lua_setfield(L, -2, "data");
}

// Answers the list of the events that arrived since the last call, which the peer hands over before any of them becomes a table.
int PeerBinding::receive(lua_State* L) {
    const haylen::net::Peer& peer = checkOpen(L);
    std::vector<Received> events;
    // clang-format off
    peer.receive([&events](const haylen::net::Peer::Event& event) {
        const std::string data(reinterpret_cast<const char*>(event.data.data()), event.data.size());
        events.push_back(Received{.kind = event.kind, .player = event.player, .channel = event.channel, .data = data, .address = std::string(event.address), .mayReturn = event.mayReturn, .returned = event.returned});
    });
    // clang-format on

    lua_createtable(L, static_cast<int>(events.size()), 0);
    for (std::size_t index = 0; index < events.size(); ++index) {
        pushEvent(L, events[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int PeerBinding::stats(lua_State* L) {
    const haylen::net::Peer& peer = checkOpen(L);
    const haylen::net::Peer::Stats figures = peer.getStats(lua::Stack::read<std::uint32_t>(L, 2));
    lua_createtable(L, 0, 5);
    lua::Stack::push(L, figures.roundTrip);
    lua_setfield(L, -2, "roundTrip");
    lua::Stack::push(L, figures.loss);
    lua_setfield(L, -2, "loss");
    lua::Stack::push(L, figures.sentBytes);
    lua_setfield(L, -2, "sentBytes");
    lua::Stack::push(L, figures.receivedBytes);
    lua_setfield(L, -2, "receivedBytes");
    lua::Stack::push(L, figures.relayed);
    lua_setfield(L, -2, "relayed");
    return 1;
}

int PeerBinding::disconnect(lua_State* L) {
    checkOpen(L).disconnect(lua::Stack::read<std::uint32_t>(L, 2));
    return 0;
}

// Leaves the session, after which the peer refuses every call. Closing a closed peer does nothing.
int PeerBinding::close(lua_State* L) {
    lua::Userdata::check<haylen::net::Peer>(L, 1) = haylen::net::Peer(haylen::net::PeerClient());
    return 0;
}

void PeerBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newPeer", &lua::Binding::native<&Failures::coded<&newPeer>>},
        {"newLocalNetwork", &lua::Binding::native<&Failures::coded<&newLocalNetwork>>},
        {"newWebRtcSession", &lua::Binding::native<&Failures::coded<&newWebRtcSession>>},
        {"newDirectSession", &lua::Binding::native<&Failures::coded<&newDirectSession>>},
        {"newWebTransportSession", &lua::Binding::native<&Failures::coded<&newWebTransportSession>>},
        {"newWebSocketServer", &lua::Binding::native<&Failures::coded<&newWebSocketServer>>},
        {"newWebTransportServer", &lua::Binding::native<&Failures::coded<&newWebTransportServer>>},
        {"newUdpSession", &lua::Binding::native<&Failures::coded<&newUdpSession>>},
        {"addSharedPeer", &lua::Binding::native<&Failures::coded<&addSharedPeer>>},
        {"findSharedPeer", &lua::Binding::native<&Failures::coded<&findSharedPeer>>},
        {"sessionKeys", &lua::Binding::native<&Failures::coded<&sessionKeys>>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

template <typename Session> void PeerBinding::installSession(lua_State* L) {
    lua::ClassBuilder<Session>(L).function("addPeer", &lua::Binding::native<&Failures::coded<&addSessionPeer<Session>>>).function("connect", &lua::Binding::native<&Failures::coded<&connect<Session>>>).function("signal", &lua::Binding::native<&Failures::coded<&signal<Session>>>).function("receive", &lua::Binding::native<&Failures::coded<&receiveSession<Session>>>).install();
}

void PeerBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::net::LocalNetwork>(L).function("addPeer", &lua::Binding::native<&Failures::coded<&addPeer>>).function("advance", &lua::Binding::native<&Failures::coded<&advance>>).property("time", &lua::Binding::native<&Failures::coded<&getTime>>).install();
    installSession<haylen::net::WebRtcSession>(L);
    installSession<haylen::net::DirectSession>(L);
    lua::ClassBuilder<haylen::net::WebTransportSession>(L).function("addPeer", &lua::Binding::native<&Failures::coded<&addTransportPeer>>).function("receive", &lua::Binding::native<&Failures::coded<&receiveNotices<haylen::net::WebTransportSession>>>).install();
    lua::ClassBuilder<haylen::net::WebSocketServer>(L).function("addPeer", &lua::Binding::native<&Failures::coded<&addServerPeer<haylen::net::WebSocketServer>>>).property("port", &lua::Binding::native<&Failures::coded<&getPort<haylen::net::WebSocketServer>>>).install();
    lua::ClassBuilder<haylen::net::WebTransportServer>(L).function("addPeer", &lua::Binding::native<&Failures::coded<&addServerPeer<haylen::net::WebTransportServer>>>).function("receive", &lua::Binding::native<&Failures::coded<&receiveNotices<haylen::net::WebTransportServer>>>).property("port", &lua::Binding::native<&Failures::coded<&getPort<haylen::net::WebTransportServer>>>).property("certificateHash", &lua::Binding::native<&Failures::coded<&getCertificateHash>>).install();
    lua::ClassBuilder<haylen::net::UdpSession>(L).function("addPeer", &lua::Binding::native<&Failures::coded<&addUdpPeer>>).function("receive", &lua::Binding::native<&Failures::coded<&receiveNotices<haylen::net::UdpSession>>>).function("tokenData", &lua::Binding::native<&Failures::coded<&tokenData>>).property("port", &lua::Binding::native<&Failures::coded<&getUdpPort>>).install();
    lua::ClassBuilder<haylen::net::Peer>(L).function("maxMessageSize", &lua::Binding::native<&Failures::coded<&maxMessageSize>>).function("send", &lua::Binding::native<&Failures::coded<&send>>).function("receive", &lua::Binding::native<&Failures::coded<&receive>>).function("stats", &lua::Binding::native<&Failures::coded<&stats>>).function("disconnect", &lua::Binding::native<&Failures::coded<&disconnect>>).function("close", &lua::Binding::native<&Failures::coded<&close>>).function("startRecording", &lua::Binding::native<&Failures::coded<&PeerToolsBinding::startRecording>>).function("stopRecording", &lua::Binding::native<&Failures::coded<&PeerToolsBinding::stopRecording>>).property("localPlayer", &lua::Binding::native<&Failures::coded<&getLocalPlayer>>).property("role", &lua::Binding::native<&Failures::coded<&getRole>>).install();
}

} // namespace haylen::lua::net
