// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `809e07ae10cac1b3c0cd88011a21dc47c131723e2e4aace0b92a19ca6dda12f2`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/ui/NavigationEffectClient.hpp"
#include "haylen/ui/NavigationEffectProvider.hpp"

namespace haylen::lua::ui {

// The provider of the interface `haylen.ui.NavigationEffect` that a Lua table gives, calling the method of the table with the name of each function. How a screen of the navigation looks at a point of its transition, which `haylen.ui.NavigationEffects` keeps by name, such as an effect that flips the screens like cards. The navigation asks it in every frame of a transition for each screen that comes or goes, and draws the screen, with the surface of its presentation, moved by the offset of the pose and scaled around its center, faded and tinted by the rest of it.
class ScriptedNavigationEffectProvider final : public haylen::ui::NavigationEffectProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedNavigationEffectProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.NavigationEffect";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] haylen::ui::NavigationEffectClient::Pose pose(const haylen::ui::NavigationEffectClient::Frame& frame) override {
        haylen::ui::NavigationEffectClient::Pose result{};
        // clang-format off
        runMethod("pose", [&](lua_State* L) {
            pushUiNavigationEffectFrame(L, frame);
            callMethod(L, 1, 1);
            result = readUiNavigationEffectPose(L, -1);
        });
        // clang-format on
        return result;
    }

  private:
    static void pushUiNavigationEffectFrame(lua_State* L, const haylen::ui::NavigationEffectClient::Frame& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.distance);
        lua_setfield(L, -2, "distance");
        haylen::lua::Stack::push(L, value.across);
        lua_setfield(L, -2, "across");
        haylen::lua::Stack::push(L, value.below);
        lua_setfield(L, -2, "below");
        haylen::lua::Stack::push(L, value.above);
        lua_setfield(L, -2, "above");
        haylen::lua::Stack::push(L, value.reducedMotion);
        lua_setfield(L, -2, "reducedMotion");
    }

    [[nodiscard]] static haylen::ui::NavigationEffectClient::Pose readUiNavigationEffectPose(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::NavigationEffectClient::Pose result;
        lua_getfield(L, table, "offset");
        if (!lua_isnil(L, -1)) {
            result.offset = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "scale");
        if (!lua_isnil(L, -1)) {
            result.scale = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "opacity");
        if (!lua_isnil(L, -1)) {
            result.opacity = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "tint");
        if (!lua_isnil(L, -1)) {
            result.tint = haylen::lua::Stack::read<haylen::math::Color>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::ui
