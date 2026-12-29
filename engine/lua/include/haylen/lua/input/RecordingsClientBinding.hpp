// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `88cfaa6ca776a25eb2d64ce8622491be73d95741873a0bd4b2412b3b08e7f951`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/input/RecordingsClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::input {

// The client of the service `haylen.input.Recordings` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The input of a run on every fixed step, which plugins record and bring back, such as the replays of a match: one number for each player on each step, whose bit `n` is the button `n` of the recording, with data of the app and an optional hash of its state on each step that tells where a replay goes another way. The function `readStepButtons` of `haylen.input.ActionMaps` reads such a number from a map, and `haylen.input.Playbacks` hands the steps back.
class RecordingsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.input.Recordings";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 9> methods{{
            {"create", &create},
            {"decode", &decode},
            {"release", &release},
            {"describe", &describe},
            {"getButtons", &getButtons},
            {"write", &write},
            {"advance", &advance},
            {"encode", &encode},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int create(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::RecordingsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto owner = haylen::lua::ContractValues::readOwner(L, 2);
            const auto options = readInputRecordingsOptions(L, 3, storage);
            const auto result = client.create(owner, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int decode(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::RecordingsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto bytes = haylen::lua::ContractValues::readBytes(L, 2, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto result = client.decode(bytes, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::RecordingsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto recording = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.release(recording);
            return 0;
        });
        // clang-format on
    }

    static int describe(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::RecordingsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto recording = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.describe(recording);
            pushInputRecordingsDescription(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getButtons(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::RecordingsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto recording = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto buttons = haylen::lua::ContractValues::readSink(L, 3, &pushCInputRecordingsButton, storage);
            client.getButtons(recording, buttons);
            return 0;
        });
        // clang-format on
    }

    static int write(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::RecordingsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto recording = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto player = haylen::lua::Stack::read<std::uint32_t>(L, 3);
            const auto buttons = haylen::lua::Stack::read<std::uint32_t>(L, 4);
            client.write(recording, player, buttons);
            return 0;
        });
        // clang-format on
    }

    static int advance(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::RecordingsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto recording = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto step = readInputRecordingsStep(L, 3);
            client.advance(recording, step);
            return 0;
        });
        // clang-format on
    }

    static int encode(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::RecordingsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto recording = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.encode(recording);
            haylen::lua::ContractValues::pushBytes(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushCInputRecordingsButton(lua_State* L, const void* value) {
        pushInputRecordingsButton(L, haylen::core::ContractStruct::read<haylen::input::RecordingsClient::Button>(value));
    }

    static void pushInputRecordingsButton(lua_State* L, const haylen::input::RecordingsClient::Button& value) {
        lua_createtable(L, 0, 1);
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
    }

    static void pushInputRecordingsDescription(lua_State* L, const haylen::input::RecordingsClient::Description& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.players);
        lua_setfield(L, -2, "players");
        haylen::lua::Stack::push(L, value.buttons);
        lua_setfield(L, -2, "buttons");
        haylen::lua::Stack::push(L, value.steps);
        lua_setfield(L, -2, "steps");
        haylen::lua::Stack::push(L, value.data);
        lua_setfield(L, -2, "data");
    }

    [[nodiscard]] static haylen::input::RecordingsClient::Options readInputRecordingsOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::RecordingsClient::Options result;
        haylen::lua::ContractValues::readField(L, table, "buttons", [&] { result.buttons = readStringList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "players", [&] { result.players = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "data", [&] { result.data = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::input::RecordingsClient::Step readInputRecordingsStep(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::RecordingsClient::Step result;
        haylen::lua::ContractValues::readField(L, table, "hashed", [&] { result.hashed = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "hash", [&] { result.hash = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenString> readStringList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenString> items = storage.makeItems<HaylenString>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::core::ContractValues::toC(storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1))); });
        }
        return items;
    }
};

} // namespace haylen::lua::input
