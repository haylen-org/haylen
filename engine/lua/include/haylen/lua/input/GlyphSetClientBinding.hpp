// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `ad826ba48d88be9ebaec11ad6fa5350300a6e2efdf950f0fe1a80d5cb82e5c60`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/input/GamepadLabels.hpp"
#include "haylen/input/GlyphSetClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::input {

// The client of the interface `haylen.input.GlyphSet` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A set of glyphs that a plugin implements, the pictures of the controls of the devices it knows, such as the buttons of the gamepads of a console or the keys of a keyboard in the art of an app, which prompts show for the bindings of the actions.
class GlyphSetClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.input.GlyphSet";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"find", &find},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int find(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::GlyphSetClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto request = readInputGlyphSetRequest(L, 2, storage);
            const auto result = client.find(request);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::input::GlyphSetClient::Request readInputGlyphSetRequest(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::GlyphSetClient::Request result;
        lua_getfield(L, table, "binding");
        if (!lua_isnil(L, -1)) {
            result.binding = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "gamepad");
        if (!lua_isnil(L, -1)) {
            result.gamepad = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "labels");
        if (!lua_isnil(L, -1)) {
            result.labels = haylen::lua::Stack::read<haylen::input::GamepadLabels>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "gamepadName");
        if (!lua_isnil(L, -1)) {
            result.gamepadName = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::input
