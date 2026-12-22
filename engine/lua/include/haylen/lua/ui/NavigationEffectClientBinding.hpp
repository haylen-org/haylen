// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `290723dd96de284829fb8229e46f885bc97fef0865ad953e37c106085fc7de60`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/ui/NavigationEffectClient.hpp"

namespace haylen::lua::ui {

// The client of the interface `haylen.ui.NavigationEffect` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. How a screen of the navigation looks at a point of its transition, which `haylen.ui.NavigationEffects` keeps by name, such as an effect that flips the screens like cards. The navigation asks it in every frame of a transition for each screen that comes or goes, and draws the screen, with the surface of its presentation, moved by the offset of the pose and scaled around its center, faded and tinted by the rest of it.
class NavigationEffectClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.NavigationEffect";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"pose", &pose},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int pose(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationEffectClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto frame = readUiNavigationEffectFrame(L, 2);
            const auto result = client.pose(frame);
            pushUiNavigationEffectPose(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushUiNavigationEffectPose(lua_State* L, const haylen::ui::NavigationEffectClient::Pose& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.offset);
        lua_setfield(L, -2, "offset");
        haylen::lua::Stack::push(L, value.scale);
        lua_setfield(L, -2, "scale");
        haylen::lua::Stack::push(L, value.opacity);
        lua_setfield(L, -2, "opacity");
        haylen::lua::Stack::push(L, value.tint);
        lua_setfield(L, -2, "tint");
    }

    [[nodiscard]] static haylen::ui::NavigationEffectClient::Frame readUiNavigationEffectFrame(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::NavigationEffectClient::Frame result;
        lua_getfield(L, table, "distance");
        if (!lua_isnil(L, -1)) {
            result.distance = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "across");
        if (!lua_isnil(L, -1)) {
            result.across = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "below");
        if (!lua_isnil(L, -1)) {
            result.below = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "above");
        if (!lua_isnil(L, -1)) {
            result.above = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "reducedMotion");
        if (!lua_isnil(L, -1)) {
            result.reducedMotion = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::ui
