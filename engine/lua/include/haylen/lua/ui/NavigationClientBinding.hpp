// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `c4cfbe28206207e823d90a515f25feb89c68324f5f65241ca7d56efcda1a232d`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/ui/NavigationClient.hpp"

namespace haylen::lua::ui {

// The client of the service `haylen.ui.Navigation` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The navigation between the screens of the app: its stacks, tabs, splits, presentations and messages.
class NavigationClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.Navigation";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"canGoBack", &canGoBack},
            {"goBack", &goBack},
            {"showMessage", &showMessage},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int canGoBack(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.canGoBack();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int goBack(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.goBack();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int showMessage(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto properties = haylen::lua::VariantConverter::read(L, 2);
            client.showMessage(properties);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::ui
