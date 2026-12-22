// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `9bdaf5fad0d7280f4cb0fed0acc1014d6185abb48f1a419c3e5bc7547bdc31de`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/ui/MessageStyleClient.hpp"

namespace haylen::lua::ui {

// The client of the interface `haylen.ui.MessageStyle` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. How the messages of a style behave, which `haylen.ui.MessageStyles` keeps by name, such as a bubble of a chat. The theme paints every style. The service reads the traits of the style once as it adds it, and a message keeps them from the moment it is shown.
class MessageStyleClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.MessageStyle";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"describe", &describe},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int describe(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::MessageStyleClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.describe();
            pushUiMessageStyleTraits(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushUiMessageStyleTraits(lua_State* L, const haylen::ui::MessageStyleClient::Traits& value) {
        lua_createtable(L, 0, 8);
        haylen::lua::Stack::push(L, value.position);
        lua_setfield(L, -2, "position");
        haylen::lua::Stack::push(L, value.duration);
        lua_setfield(L, -2, "duration");
        haylen::lua::Stack::push(L, value.actionDuration);
        lua_setfield(L, -2, "actionDuration");
        haylen::lua::Stack::push(L, value.limit);
        lua_setfield(L, -2, "limit");
        haylen::lua::Stack::push(L, value.replaces);
        lua_setfield(L, -2, "replaces");
        haylen::lua::Stack::push(L, value.fill);
        lua_setfield(L, -2, "fill");
        haylen::lua::Stack::push(L, value.corners);
        lua_setfield(L, -2, "corners");
        haylen::lua::Stack::push(L, value.travel);
        lua_setfield(L, -2, "travel");
    }
};

} // namespace haylen::lua::ui
