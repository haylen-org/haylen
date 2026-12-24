// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `d117da77d45c37d2900617eebe701e3d4d06e63f59b30469084f296b639f38fa`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/ui/GuiAnchorClient.hpp"

namespace haylen::lua::ui {

// The client of the interface `haylen.ui.GuiAnchor` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. Places a GUI on the screen in every frame from something the UI knows nothing of, such as a point of a world that a camera sees or a place on a map. The function `setAnchor` of `haylen.ui.Guis` gives one to a GUI.
class GuiAnchorClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.GuiAnchor";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"locate", &locate},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int locate(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::GuiAnchorClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto frame = readUiGuiAnchorFrame(L, 2);
            const auto result = client.locate(frame);
            pushUiGuiAnchorSpot(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::GuiAnchorClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }

    static void pushUiGuiAnchorLeader(lua_State* L, const haylen::ui::GuiAnchorClient::Leader& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.point);
        lua_setfield(L, -2, "point");
        haylen::lua::Stack::push(L, value.color);
        lua_setfield(L, -2, "color");
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
    }

    static void pushUiGuiAnchorSpot(lua_State* L, const haylen::ui::GuiAnchorClient::Spot& value) {
        lua_createtable(L, 0, 11);
        haylen::lua::Stack::push(L, value.visible);
        lua_setfield(L, -2, "visible");
        haylen::lua::Stack::push(L, value.point);
        lua_setfield(L, -2, "point");
        haylen::lua::Stack::push(L, value.pivot);
        lua_setfield(L, -2, "pivot");
        haylen::lua::Stack::push(L, value.scale);
        lua_setfield(L, -2, "scale");
        haylen::lua::Stack::push(L, value.opacity);
        lua_setfield(L, -2, "opacity");
        haylen::lua::Stack::push(L, value.distance);
        lua_setfield(L, -2, "distance");
        haylen::lua::Stack::push(L, value.clampToScreen);
        lua_setfield(L, -2, "clampToScreen");
        haylen::lua::Stack::push(L, value.arrow);
        lua_setfield(L, -2, "arrow");
        haylen::lua::Stack::push(L, value.area);
        lua_setfield(L, -2, "area");
        haylen::lua::Stack::push(L, value.moving);
        lua_setfield(L, -2, "moving");
        pushUiGuiAnchorLeader(L, value.leader);
        lua_setfield(L, -2, "leader");
    }

    [[nodiscard]] static haylen::ui::GuiAnchorClient::Frame readUiGuiAnchorFrame(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::GuiAnchorClient::Frame result;
        haylen::lua::ContractValues::readField(L, table, "display", [&] { result.display = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "safe", [&] { result.safe = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "number", [&] { result.number = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "seconds", [&] { result.seconds = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::ui
