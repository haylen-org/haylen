// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `bde4effc34145503332289c1ba5ddb2be052502ffe9bdb621a3f07992a2cd543`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/StageHookClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The client of the interface `haylen.core.StageHook` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A hook of a stage of the frame that a plugin adds while the app runs.
class StageHookClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.core.StageHook";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"run", &run},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int run(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::StageHookClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto context = readCoreStageHookContext(L, 2);
            client.run(context);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::core::StageHookClient::Context readCoreStageHookContext(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::core::StageHookClient::Context result;
        lua_getfield(L, table, "stage");
        if (!lua_isnil(L, -1)) {
            result.stage = haylen::lua::ContractValues::readName(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "frame");
        if (!lua_isnil(L, -1)) {
            result.frame = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "delta");
        if (!lua_isnil(L, -1)) {
            result.delta = haylen::lua::Stack::read<double>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "step");
        if (!lua_isnil(L, -1)) {
            result.step = haylen::lua::Stack::read<double>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::core
