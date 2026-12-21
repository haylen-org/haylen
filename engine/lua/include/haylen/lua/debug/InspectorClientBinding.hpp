// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `ddf9a89342d3cd927e552d7973be99dfde1b23ccb48ffd08c940420e200f99b7`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/debug/InspectorClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::debug {

// The client of the service `haylen.debug.Inspector` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The inspector, which lists and edits the values of the scenes, the autoloads, the watched values, the globals, the selection and the native objects of the app by path, such as `scenes.1`, and shows them in its window, in development runs and wherever the setting `debug.console` of `haylen.json` turns it on.
class InspectorClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.debug.Inspector";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 5> methods{{
            {"setVisible", &setVisible},
            {"isVisible", &isVisible},
            {"list", &list},
            {"set", &set},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int setVisible(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::InspectorClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto visible = haylen::lua::Stack::read<bool>(L, 2);
            client.setVisible(visible);
            return 0;
        });
        // clang-format on
    }

    static int isVisible(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::InspectorClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isVisible();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int list(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::InspectorClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto path = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.list(path);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int set(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::InspectorClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto path = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto value = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            client.set(path, value);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::debug
