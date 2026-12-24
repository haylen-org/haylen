// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `07dac29eaff49d10b02357cbc30a61f809cf9a56ffb974f17b47048e2af2fdfb`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/ui/RouteScreensClient.hpp"

namespace haylen::lua::ui {

// The client of the interface `haylen.ui.RouteScreens` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. What makes the screens of the routes of a router of `haylen.ui.Routers`.
class RouteScreensClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.RouteScreens";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"makeScreen", &makeScreen},
            {"unmatched", &unmatched},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int makeScreen(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::RouteScreensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto route = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto parameters = haylen::lua::VariantConverter::read(L, 3);
            const auto result = client.makeScreen(route, parameters);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.ui.Screen");
            return 1;
        });
        // clang-format on
    }

    static int unmatched(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::RouteScreensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto link = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            client.unmatched(link);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::ui
