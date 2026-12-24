// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `d89e714e64df972cd9bc13b7bd7f4a83c68a972802becfb4dc2e390f52e31d4f`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/ui/ThemesClient.hpp"

namespace haylen::lua::ui {

// The client of the service `haylen.ui.Themes` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The themes that the GUIs draw with, among which the app picks the theme on screen by name. The UI keeps the name that the app picked, so it draws the theme `dark` once the last theme of that name leaves and shows a theme of the name again once one is added.
class ThemesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.Themes";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 6> methods{{
            {"add", &add},
            {"remove", &remove},
            {"setActive", &setActive},
            {"getActive", &getActive},
            {"isMoving", &isMoving},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ThemesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto definition = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto base = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            const auto result = client.add(definition, base, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ThemesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto theme = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(theme);
            return 0;
        });
        // clang-format on
    }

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
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::ThemesClient::Change result;
        haylen::lua::ContractValues::readField(L, table, "seconds", [&] { result.seconds = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::ui
