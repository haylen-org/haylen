// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `aab9b09316a51f7f9642d128076ac6ad2959e30ef67f776390ef88e9a8071c70`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/debug/StatisticsClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::debug {

// The client of the service `haylen.debug.Statistics` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The statistics of the engine, the numbers that the statistics window shows and that `debug.stats` hands scripts, such as the draw calls, the memory of the GPU and the slowest frames, which a plugin that follows the performance on the devices of the players reads when it needs them.
class StatisticsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.debug.Statistics";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"read", &read},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int read(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::StatisticsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto values = haylen::lua::ContractValues::readSink(L, 2, &pushCDebugStatisticsValue, storage);
            client.read(values);
            return 0;
        });
        // clang-format on
    }

    static void pushCDebugStatisticsValue(lua_State* L, const void* value) {
        pushDebugStatisticsValue(L, haylen::core::ContractStruct::read<haylen::debug::StatisticsClient::Value>(value));
    }

    static void pushDebugStatisticsValue(lua_State* L, const haylen::debug::StatisticsClient::Value& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.number);
        lua_setfield(L, -2, "number");
        haylen::lua::Stack::push(L, value.unit);
        lua_setfield(L, -2, "unit");
    }
};

} // namespace haylen::lua::debug
