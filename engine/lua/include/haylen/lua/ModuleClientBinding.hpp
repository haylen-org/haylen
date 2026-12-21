// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `8b9e62c184b2940168f94ab0a60a62818fc0fffe09ef1c3c0015f8791d2d2841`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ModuleClient.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua {

// The client of the interface `haylen.lua.Module` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A Lua module of a plugin, which the Lua layer builds the first time a script requires it.
class ModuleClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.lua.Module";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"getSource", &getSource},
            {"getFieldCount", &getFieldCount},
            {"getField", &getField},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getSource(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::lua::ModuleClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getSource();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getFieldCount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::lua::ModuleClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getFieldCount();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getField(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::lua::ModuleClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto result = client.getField(index);
            pushLuaModuleField(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushLuaModuleField(lua_State* L, const haylen::lua::ModuleClient::Field& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::ContractValues::pushInstance(L, value.object);
        lua_setfield(L, -2, "object");
    }
};

} // namespace haylen::lua
