// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `142cbb1c2505cf1519f4b355c04d0c4a0c17dfb348793ccc5fce2859530f82ca`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/ui/GuiAnchorClient.hpp"
#include "haylen/ui/GuiAnchorProvider.hpp"

namespace haylen::lua::ui {

// The provider of the interface `haylen.ui.GuiAnchor` that a Lua table gives, calling the method of the table with the name of each function. Places a GUI on the screen in every frame from something the UI knows nothing of, such as a point of a world that a camera sees or a place on a map. The function `setAnchor` of `haylen.ui.Guis` gives one to a GUI.
class ScriptedGuiAnchorProvider final : public haylen::ui::GuiAnchorProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedGuiAnchorProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.GuiAnchor";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"locate"});
    }

    [[nodiscard]] haylen::ui::GuiAnchorClient::Spot locate(const haylen::ui::GuiAnchorClient::Frame& frame) override {
        haylen::ui::GuiAnchorClient::Spot result{};
        // clang-format off
        runMethod("locate", [&](lua_State* L) {
            pushUiGuiAnchorFrame(L, frame);
            callMethod(L, 1, 1);
            result = readUiGuiAnchorSpot(L, -1);
        });
        // clang-format on
        return result;
    }

    void release() noexcept override {
        if (isBound()) {
            try {
                // clang-format off
                static_cast<void>(tryMethod("release", [&](lua_State* L) {
                    callMethod(L, 0, 0);
                }));
                // clang-format on
            } catch (const std::exception& failure) {
                reportFailure(failure);
            }
        }
        finish();
    }

  private:
    static void pushUiGuiAnchorFrame(lua_State* L, const haylen::ui::GuiAnchorClient::Frame& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.display);
        lua_setfield(L, -2, "display");
        haylen::lua::Stack::push(L, value.safe);
        lua_setfield(L, -2, "safe");
        haylen::lua::Stack::push(L, value.number);
        lua_setfield(L, -2, "number");
        haylen::lua::Stack::push(L, value.seconds);
        lua_setfield(L, -2, "seconds");
    }

    [[nodiscard]] static haylen::ui::GuiAnchorClient::Leader readUiGuiAnchorLeader(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::GuiAnchorClient::Leader result;
        haylen::lua::ContractValues::readField(L, table, "point", [&] { result.point = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "color", [&] { result.color = haylen::lua::Stack::read<haylen::math::Color>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "width", [&] { result.width = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::ui::GuiAnchorClient::Spot readUiGuiAnchorSpot(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::GuiAnchorClient::Spot result;
        haylen::lua::ContractValues::readField(L, table, "visible", [&] { result.visible = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "point", [&] { result.point = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "pivot", [&] { result.pivot = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "scale", [&] { result.scale = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "opacity", [&] { result.opacity = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "distance", [&] { result.distance = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "clampToScreen", [&] { result.clampToScreen = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "arrow", [&] { result.arrow = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "area", [&] { result.area = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "moving", [&] { result.moving = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "leader", [&] { result.leader = readUiGuiAnchorLeader(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::ui
