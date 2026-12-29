#include "net/PeerToolsBinding.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/net/NetworkConditions.hpp"
#include "haylen/net/PeerWatch.hpp"
#include "net/Failures.hpp"
#include "net/PeerBinding.hpp"

namespace haylen::lua::net {

// Simulates a network with `setConditions({latency = seconds, jitter = seconds, loss = share, bandwidth = bytes})` or with the name of a profile, where every option left out is 0.
int PeerToolsBinding::setConditions(lua_State* L) {
    using haylen::net::NetworkConditions;
    NetworkConditions value;
    if (lua_type(L, 1) == LUA_TSTRING) {
        value = NetworkConditions::get(lua::Stack::read<NetworkConditions::Profile>(L, 1));
    } else {
        luaL_checktype(L, 1, LUA_TTABLE);
        const lua::Options fields(L, 1, {kConditions});
        fields.read("latency", value.latency);
        fields.read("jitter", value.jitter);
        fields.read("loss", value.loss);
        fields.read("bandwidth", value.bandwidth);
    }

    PeerBinding::getWatch(L).setConditions(value);
    return 0;
}

// Answers the simulated network as a table, with the name of its profile while it is one.
int PeerToolsBinding::conditions(lua_State* L) {
    const haylen::net::NetworkConditions& value = PeerBinding::getWatch(L).getConditions();
    lua_createtable(L, 0, 5);
    lua::Stack::push(L, value.latency);
    lua_setfield(L, -2, "latency");
    lua::Stack::push(L, value.jitter);
    lua_setfield(L, -2, "jitter");
    lua::Stack::push(L, value.loss);
    lua_setfield(L, -2, "loss");
    lua::Stack::push(L, value.bandwidth);
    lua_setfield(L, -2, "bandwidth");
    if (const std::optional<haylen::net::NetworkConditions::Profile> profile = value.findProfile()) {
        lua::Stack::push(L, *profile);
        lua_setfield(L, -2, "profile");
    }

    return 1;
}

int PeerToolsBinding::connections(lua_State* L) {
    std::vector<haylen::net::PeerWatch::Connection> found;
    PeerBinding::getWatch(L).readConnections(found);
    lua_createtable(L, static_cast<int>(found.size()), 0);
    for (std::size_t index = 0; index < found.size(); ++index) {
        const haylen::net::PeerWatch::Connection& connection = found[index];
        lua_createtable(L, 0, 9);
        lua::Stack::push(L, connection.localPlayer);
        lua_setfield(L, -2, "localPlayer");
        lua::Stack::push(L, connection.role);
        lua_setfield(L, -2, "role");
        lua::Stack::push(L, connection.player);
        lua_setfield(L, -2, "player");
        lua::Stack::push(L, connection.stats.roundTrip);
        lua_setfield(L, -2, "roundTrip");
        lua::Stack::push(L, connection.jitter);
        lua_setfield(L, -2, "jitter");
        lua::Stack::push(L, connection.stats.loss);
        lua_setfield(L, -2, "loss");
        lua::Stack::push(L, connection.sentRate);
        lua_setfield(L, -2, "sentRate");
        lua::Stack::push(L, connection.receivedRate);
        lua_setfield(L, -2, "receivedRate");
        lua::Stack::push(L, connection.stats.relayed);
        lua_setfield(L, -2, "relayed");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Records what the peer hears and sends with `peer:startRecording({maxBytes = bytes})`, until `peer:stopRecording()` returns the recording as a string of bytes.
int PeerToolsBinding::startRecording(lua_State* L) {
    const haylen::net::Peer& peer = PeerBinding::checkOpen(L);
    std::size_t maxBytes = haylen::net::PeerWatch::kMaxRecording;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kRecordingOptions})) {
        fields->read("maxBytes", maxBytes);
    }

    PeerBinding::getWatch(L).startRecording(peer.getClient(), maxBytes);
    return 0;
}

int PeerToolsBinding::stopRecording(lua_State* L) {
    const haylen::net::Peer& peer = PeerBinding::checkOpen(L);
    const std::vector<std::byte> bytes = PeerBinding::getWatch(L).stopRecording(peer.getClient());
    lua::Stack::push(L, std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
    return 1;
}

int PeerToolsBinding::newReplay(lua_State* L) {
    const std::string_view text = lua::Stack::read<std::string_view>(L, 1);
    const std::span<const std::byte> bytes = std::as_bytes(std::span(text.data(), text.size()));
    lua::Userdata::emplace<haylen::net::MatchReplay>(L, haylen::net::MatchReplay::create({bytes.begin(), bytes.end()}));
    return 1;
}

int PeerToolsBinding::addPeer(lua_State* L) {
    haylen::net::MatchReplay& replay = lua::Userdata::check<haylen::net::MatchReplay>(L, 1);
    lua::Userdata::emplace<haylen::net::Peer>(L, replay.addPeer());
    return 1;
}

int PeerToolsBinding::advance(lua_State* L) {
    lua::Userdata::check<haylen::net::MatchReplay>(L, 1).advance(lua::Stack::read<double>(L, 2));
    return 0;
}

// Answers the list of the messages that the recorded peer sent since the last call, each the table `{player, channel, data}`.
int PeerToolsBinding::receiveSent(lua_State* L) {
    haylen::net::MatchReplay& replay = lua::Userdata::check<haylen::net::MatchReplay>(L, 1);
    std::vector<haylen::net::MatchReplay::Sent> messages;
    replay.receiveSent([&messages](const haylen::net::MatchReplay::Sent& message) { messages.push_back(message); });
    lua_createtable(L, static_cast<int>(messages.size()), 0);
    for (std::size_t index = 0; index < messages.size(); ++index) {
        const haylen::net::MatchReplay::Sent& message = messages[index];
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, message.player);
        lua_setfield(L, -2, "player");
        lua::Stack::push(L, message.channel);
        lua_setfield(L, -2, "channel");
        lua::Stack::push(L, std::string_view(reinterpret_cast<const char*>(message.data.data()), message.data.size()));
        lua_setfield(L, -2, "data");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int PeerToolsBinding::getTime(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::net::MatchReplay>(L, 1).getTime());
    return 1;
}

int PeerToolsBinding::getDuration(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::net::MatchReplay>(L, 1).getDuration());
    return 1;
}

int PeerToolsBinding::isFinished(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::net::MatchReplay>(L, 1).isFinished());
    return 1;
}

void PeerToolsBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"setConditions", &lua::Binding::native<&Failures::coded<&setConditions>>},
        {"conditions", &lua::Binding::native<&Failures::coded<&conditions>>},
        {"connections", &lua::Binding::native<&Failures::coded<&connections>>},
        {"newReplay", &lua::Binding::native<&Failures::coded<&newReplay>>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

void PeerToolsBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::net::MatchReplay>(L).function("addPeer", &lua::Binding::native<&Failures::coded<&addPeer>>).function("advance", &lua::Binding::native<&Failures::coded<&advance>>).function("receiveSent", &lua::Binding::native<&Failures::coded<&receiveSent>>).property("time", &lua::Binding::native<&Failures::coded<&getTime>>).property("duration", &lua::Binding::native<&Failures::coded<&getDuration>>).property("finished", &lua::Binding::native<&Failures::coded<&isFinished>>).install();
}

} // namespace haylen::lua::net
