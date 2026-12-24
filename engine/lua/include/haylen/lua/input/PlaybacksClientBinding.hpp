// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `cd224c20fcd9bab6ca063165fd29b77ee776951f68057d7a676b1b42b9668167`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/input/PlaybacksClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::input {

// The client of the service `haylen.input.Playbacks` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The playbacks of the recordings of `haylen.input.Recordings`, which hand the steps of a run back one at a time in place of the devices, for replays and automated playtests. The function `play` of `haylen.input.ActionMaps` plays one into an action map, so its actions press again as they did.
class PlaybacksClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.input.Playbacks";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 7> methods{{
            {"create", &create},
            {"release", &release},
            {"getState", &getState},
            {"getMask", &getMask},
            {"advance", &advance},
            {"seek", &seek},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int create(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::PlaybacksClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto recording = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto options = readInputPlaybacksOptions(L, 4);
            const auto result = client.create(recording, owner, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::PlaybacksClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto playback = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.release(playback);
            return 0;
        });
        // clang-format on
    }

    static int getState(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::PlaybacksClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto playback = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getState(playback);
            pushInputPlaybacksState(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getMask(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::PlaybacksClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto playback = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto player = haylen::lua::Stack::read<std::uint32_t>(L, 3);
            const auto result = client.getMask(playback, player);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int advance(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::PlaybacksClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto playback = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.advance(playback);
            return 0;
        });
        // clang-format on
    }

    static int seek(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::PlaybacksClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto playback = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto step = haylen::lua::Stack::read<std::uint32_t>(L, 3);
            client.seek(playback, step);
            return 0;
        });
        // clang-format on
    }

    static void pushInputPlaybacksState(lua_State* L, const haylen::input::PlaybacksClient::State& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.step);
        lua_setfield(L, -2, "step");
        haylen::lua::Stack::push(L, value.steps);
        lua_setfield(L, -2, "steps");
        haylen::lua::Stack::push(L, value.finished);
        lua_setfield(L, -2, "finished");
        haylen::lua::Stack::push(L, value.hashed);
        lua_setfield(L, -2, "hashed");
        haylen::lua::Stack::push(L, value.hash);
        lua_setfield(L, -2, "hash");
    }

    [[nodiscard]] static haylen::input::PlaybacksClient::Options readInputPlaybacksOptions(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::PlaybacksClient::Options result;
        haylen::lua::ContractValues::readField(L, table, "step", [&] { result.step = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::input
