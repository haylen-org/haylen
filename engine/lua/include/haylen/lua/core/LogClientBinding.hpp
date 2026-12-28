// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `2b51066e9e9aea953b3313c013f6c8868405635a2326961bda2be33905482f63`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/LogClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The client of the service `haylen.core.Log` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The log of the engine, which writes every record to the log of the platform, the recent log of the debug tools and the sinks that plugins add.
class LogClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.core.Log";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"write", &write},
            {"addSink", &addSink},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int write(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::LogClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto record = readCoreLogRecord(L, 2, storage);
            client.write(record);
            return 0;
        });
        // clang-format on
    }

    static int addSink(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::LogClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto sink = haylen::lua::ContractValues::readCallback(L, 2, &pushCCoreLogRecord, storage);
            const auto options = readCoreLogSinkOptions(L, 3);
            storage.handCallbacks();
            client.addSink(sink, options);
            return 0;
        });
        // clang-format on
    }

    static void pushCCoreLogRecord(lua_State* L, const void* value) {
        pushCoreLogRecord(L, haylen::core::ContractStruct::read<haylen::core::LogClient::Record>(value));
    }

    static void pushCoreLogRecord(lua_State* L, const haylen::core::LogClient::Record& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.level);
        lua_setfield(L, -2, "level");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    [[nodiscard]] static haylen::core::LogClient::Record readCoreLogRecord(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::core::LogClient::Record result;
        haylen::lua::ContractValues::readField(L, table, "level", [&] { result.level = haylen::lua::Stack::read<haylen::core::LogClient::Level>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::core::LogClient::SinkOptions readCoreLogSinkOptions(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::core::LogClient::SinkOptions result;
        haylen::lua::ContractValues::readField(L, table, "owner", [&] { result.owner = haylen::lua::ContractValues::readOwner(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::core
