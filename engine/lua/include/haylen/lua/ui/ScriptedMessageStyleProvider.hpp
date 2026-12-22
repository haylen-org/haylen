// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `52f4afc1f19de7da625ce854210ce671223ee696304b666915be4adfc8e690a1`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/ui/MessageStyleClient.hpp"
#include "haylen/ui/MessageStyleProvider.hpp"

namespace haylen::lua::ui {

// The provider of the interface `haylen.ui.MessageStyle` that a Lua table gives, calling the method of the table with the name of each function. How the messages of a style behave, which `haylen.ui.MessageStyles` keeps by name, such as a bubble of a chat. The theme paints every style. The service reads the traits of the style once as it adds it, and a message keeps them from the moment it is shown.
class ScriptedMessageStyleProvider final : public haylen::ui::MessageStyleProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedMessageStyleProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.MessageStyle";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] haylen::ui::MessageStyleClient::Traits describe() override {
        haylen::ui::MessageStyleClient::Traits result{};
        // clang-format off
        runMethod("describe", [&](lua_State* L) {
            callMethod(L, 0, 1);
            result = readUiMessageStyleTraits(L, -1);
        });
        // clang-format on
        return result;
    }

  private:
    [[nodiscard]] static haylen::ui::MessageStyleClient::Traits readUiMessageStyleTraits(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::MessageStyleClient::Traits result;
        lua_getfield(L, table, "position");
        if (!lua_isnil(L, -1)) {
            result.position = haylen::lua::Stack::read<haylen::ui::MessageStyleClient::Position>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "duration");
        if (!lua_isnil(L, -1)) {
            result.duration = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "actionDuration");
        if (!lua_isnil(L, -1)) {
            result.actionDuration = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "limit");
        if (!lua_isnil(L, -1)) {
            result.limit = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "replaces");
        if (!lua_isnil(L, -1)) {
            result.replaces = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "fill");
        if (!lua_isnil(L, -1)) {
            result.fill = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "corners");
        if (!lua_isnil(L, -1)) {
            result.corners = haylen::lua::Stack::read<haylen::ui::MessageStyleClient::Corners>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "travel");
        if (!lua_isnil(L, -1)) {
            result.travel = haylen::lua::Stack::read<haylen::ui::MessageStyleClient::Travel>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::ui
