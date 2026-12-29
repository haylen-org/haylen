// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `43337c5c5fb69eb8b45396dfea4c139df917026550892b9691e7d4c3ce573e4d`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/input/PlaybacksClient.hpp"
#include "haylen/input/PlaybacksProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::input {

// The provider of the service `haylen.input.Playbacks` that a Lua table gives, calling the method of the table with the name of each function. The playbacks of the recordings of `haylen.input.Recordings`, which hand the steps of a run back one at a time in place of the devices, for replays and automated playtests. The function `play` of `haylen.input.ActionMaps` plays one into an action map, so its actions press again as they did.
class ScriptedPlaybacksProvider final : public haylen::input::PlaybacksProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedPlaybacksProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.input.Playbacks";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"create", "release", "getState", "getMask", "advance", "seek"});
    }

    [[nodiscard]] HaylenHandle create(HaylenHandle recording, HaylenOwner owner, const haylen::input::PlaybacksClient::Options& options) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("create", [&](lua_State* L) {
            haylen::lua::Stack::push(L, recording);
            haylen::lua::ContractValues::pushOwner(L, owner);
            pushInputPlaybacksOptions(L, options);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void release(HaylenHandle playback) override {
        // clang-format off
        runMethod("release", [&](lua_State* L) {
            haylen::lua::Stack::push(L, playback);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::input::PlaybacksClient::State getState(HaylenHandle playback) override {
        haylen::input::PlaybacksClient::State result{};
        // clang-format off
        runMethod("getState", [&](lua_State* L) {
            haylen::lua::Stack::push(L, playback);
            callMethod(L, 1, 1);
            result = readInputPlaybacksState(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::uint32_t getMask(HaylenHandle playback, std::uint32_t player) override {
        std::uint32_t result{};
        // clang-format off
        runMethod("getMask", [&](lua_State* L) {
            haylen::lua::Stack::push(L, playback);
            haylen::lua::Stack::push(L, player);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        });
        // clang-format on
        return result;
    }

    void advance(HaylenHandle playback) override {
        // clang-format off
        runMethod("advance", [&](lua_State* L) {
            haylen::lua::Stack::push(L, playback);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void seek(HaylenHandle playback, std::uint32_t step) override {
        // clang-format off
        runMethod("seek", [&](lua_State* L) {
            haylen::lua::Stack::push(L, playback);
            haylen::lua::Stack::push(L, step);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

  private:
    static void pushInputPlaybacksOptions(lua_State* L, const haylen::input::PlaybacksClient::Options& value) {
        lua_createtable(L, 0, 1);
        haylen::lua::Stack::push(L, value.step);
        lua_setfield(L, -2, "step");
    }

    [[nodiscard]] static haylen::input::PlaybacksClient::State readInputPlaybacksState(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::PlaybacksClient::State result;
        haylen::lua::ContractValues::readField(L, table, "step", [&] { result.step = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "steps", [&] { result.steps = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "finished", [&] { result.finished = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "hashed", [&] { result.hashed = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "hash", [&] { result.hash = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::input
