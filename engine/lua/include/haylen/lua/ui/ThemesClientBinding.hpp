// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `b21cc88247fe2c52dbe3b635cce371e230e7f7327f18c47fc3b21a38ea4488c3`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/ui/ThemesClient.hpp"

namespace haylen::lua::ui {

// The client of the service `haylen.ui.Themes` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The themes that the GUIs draw with, among which the app picks the theme on screen by name.
class ThemesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.Themes";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"setActive", &setActive},
            {"getActive", &getActive},
            {"isMoving", &isMoving},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int setActive(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ThemesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto options = readUiThemesChange(L, 3);
            client.setActive(name, options);
            return 0;
        });
        // clang-format on
    }

    static int getActive(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ThemesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getActive();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int isMoving(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ThemesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isMoving();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::ui::ThemesClient::Change readUiThemesChange(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::ThemesClient::Change result;
        lua_getfield(L, table, "seconds");
        if (!lua_isnil(L, -1)) {
            result.seconds = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::ui
