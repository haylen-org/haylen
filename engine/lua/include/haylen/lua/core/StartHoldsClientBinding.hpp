// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `8133775b054cc44fc4ce6a380094e7e74e04a179cfa95a2e07a501e48ad07ae3`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/StartHoldsClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The client of the service `haylen.core.StartHolds` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The holds of the start of the app: while a hold lasts, the engine and its plugins run frames and the app waits, such as while the content that it needs downloads or a plugin signs in, and the app starts in the first frame after the last hold ends.
class StartHoldsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.core.StartHolds";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"hold", &hold},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int hold(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::StartHoldsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto options = readCoreStartHoldsOptions(L, 2, storage);
            client.hold(options);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::core::StartHoldsClient::Options readCoreStartHoldsOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::core::StartHoldsClient::Options result;
        lua_getfield(L, table, "owner");
        if (!lua_isnil(L, -1)) {
            result.owner = haylen::lua::ContractValues::readOwner(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "seconds");
        if (!lua_isnil(L, -1)) {
            result.seconds = haylen::lua::Stack::read<double>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "reason");
        if (!lua_isnil(L, -1)) {
            result.reason = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::core
