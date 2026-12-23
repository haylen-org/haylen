#include "net/CommandHistoryBinding.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <span>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "net/Failures.hpp"

namespace haylen::lua::net {

// Makes a history with `newCommandHistory({players = count, steps = count, commandSize = bytes})`.
int CommandHistoryBinding::newCommandHistory(lua_State* L) {
    haylen::net::CommandHistory::Options options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kOptions})) {
        fields->read("players", options.players);
        fields->read("steps", options.steps);
        fields->read("commandSize", options.commandSize);
    }

    lua::Userdata::emplace<haylen::net::CommandHistory>(L, options);
    return 1;
}

std::size_t CommandHistoryBinding::readPlayer(lua_State* L, int index) {
    const auto player = lua::Stack::read<std::size_t>(L, index);
    luaL_argcheck(L, player >= 1, index, "players count from 1");
    return player - 1;
}

// Keeps a command with `history:add(player, step, command)`, where the command is a string of bytes.
int CommandHistoryBinding::add(lua_State* L) {
    haylen::net::CommandHistory& history = lua::Userdata::check<haylen::net::CommandHistory>(L, 1);
    const std::size_t player = readPlayer(L, 2);
    const auto step = lua::Stack::read<std::uint64_t>(L, 3);
    std::size_t length = 0;
    const char* text = luaL_checklstring(L, 4, &length);
    history.add(player, step, std::as_bytes(std::span<const char>(text, length)));
    return 0;
}

// Returns the command of a player in a step and whether the player sent it, with `history:get(player, step)`.
int CommandHistoryBinding::get(lua_State* L) {
    haylen::net::CommandHistory& history = lua::Userdata::check<haylen::net::CommandHistory>(L, 1);
    const std::size_t player = readPlayer(L, 2);
    const haylen::net::CommandHistory::Command command = history.get(player, lua::Stack::read<std::uint64_t>(L, 3));
    lua_pushlstring(L, reinterpret_cast<const char*>(command.bytes.data()), command.bytes.size());
    lua::Stack::push(L, command.confirmed);
    return 2;
}

int CommandHistoryBinding::takeMismatch(lua_State* L) {
    const std::optional<std::uint64_t> step = lua::Userdata::check<haylen::net::CommandHistory>(L, 1).takeMismatch();
    if (!step) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *step);
    return 1;
}

int CommandHistoryBinding::getUnconfirmedStep(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::net::CommandHistory>(L, 1).getUnconfirmedStep());
    return 1;
}

int CommandHistoryBinding::getFirstStep(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::net::CommandHistory>(L, 1).getFirstStep());
    return 1;
}

int CommandHistoryBinding::getPlayers(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::net::CommandHistory>(L, 1).getPlayers());
    return 1;
}

void CommandHistoryBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newCommandHistory", &lua::Binding::native<&Failures::coded<&newCommandHistory>>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

void CommandHistoryBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::net::CommandHistory>(L).function("add", &lua::Binding::native<&Failures::coded<&add>>).function("get", &lua::Binding::native<&Failures::coded<&get>>).function("takeMismatch", &lua::Binding::native<&Failures::coded<&takeMismatch>>).property("unconfirmedStep", &lua::Binding::native<&Failures::coded<&getUnconfirmedStep>>).property("firstStep", &lua::Binding::native<&Failures::coded<&getFirstStep>>).property("players", &lua::Binding::native<&Failures::coded<&getPlayers>>).install();
}

} // namespace haylen::lua::net
